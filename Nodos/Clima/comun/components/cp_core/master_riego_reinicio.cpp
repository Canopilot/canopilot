// Diagnóstico del último riego activo. No es una marca de admisión ni restaura trabajos/reclamos.
#include "master.h"
#include "master_internal.h"

namespace cp {

void Master::load_irrigation_active_() {
  if (this->store_ == nullptr) return;
  std::string raw;
  JsonDocument saved;
  if (this->store_->read_status("riego_act", raw) != StoreRead::FOUND || deserializeJson(saved, raw) ||
      saved["v"].as<int>() != 1 || !saved["active"].is<bool>()) return;
  this->irrigation_active_saved_ = raw;
  if (!saved["active"].as<bool>() || !saved["zone"].is<int>() || saved["zone"].as<int>() < 1 ||
      saved["zone"].as<int>() > kProgramZones || !saved["stage"].is<const char *>()) return;
  const std::string stage = saved["stage"].as<std::string>();
  if (stage != "unconfirmed" && stage != "valve_open" && stage != "pumping" && stage != "pump_stopped" &&
      stage != "valve_closed" && stage != "paused") return;
  this->irrigation_boot_zone_ = saved["zone"].as<int>();
  this->irrigation_boot_stage_ = stage;
}

void Master::persist_irrigation_active_(uint32_t now_ms) {
  if (this->store_ == nullptr) return;
  const auto &ir = this->room_.irrigation();
  // Un arranque vacío conserva el diagnóstico del reinicio anterior, incluso sin reloj.
  if (!ir.running() && this->irrigation_active_id_ == 0) return;
  if (ir.running() && ir.current_run_id() != this->irrigation_active_id_) {
    this->irrigation_active_id_ = ir.current_run_id();
    this->irrigation_active_zone_ = ir.current_zone();
    this->irrigation_confirmed_stage_ = "unconfirmed";
    this->irrigation_boot_zone_ = 0;
    this->irrigation_boot_stage_.clear();
  }
  const auto reports = [this, now_ms, &ir](const std::string &key, bool on, bool since_stage) {
    if (key.empty()) return true;
    const OutputReport report = this->room_.reported_state(key, now_ms);
    return report.has_on && report.on == on &&
        (!since_stage || ms_since(report.on_ms, now_ms) <= ir.stage_age_ms(now_ms));
  };
  const std::string stage = ir.sequence_stage();
  const auto &valve = ir.active_valve();
  const auto &pump = ir.active_pump();
  // stage() describe la orden: sólo los reportes pueden avanzar esta marca confirmada.
  if (stage == "valve_open" && reports(valve, true, true))
    this->irrigation_confirmed_stage_ = "valve_open";
  else if (stage == "pumping" && reports(valve, true, false) && reports(pump, true, true))
    this->irrigation_confirmed_stage_ = "pumping";
  else if (stage == "pump_stopped" && reports(pump, false, true))
    this->irrigation_confirmed_stage_ = "pump_stopped";
  else if (stage == "valve_closed" && reports(valve, false, true) && reports(pump, false, valve.empty()))
    this->irrigation_confirmed_stage_ = "valve_closed";
  else if (stage == "paused" && reports(valve, false, false) && reports(pump, false, false))
    this->irrigation_confirmed_stage_ = "paused";
  JsonDocument next;
  next["v"] = 1;
  next["active"] = ir.running();
  next["zone"] = this->irrigation_active_zone_;
  next["stage"] = this->irrigation_confirmed_stage_;
  const std::string raw = detail::to_json(next);
  // Sin escritura por tick: guardar sólo transiciones, y reintentar si falla.
  if (raw != this->irrigation_active_saved_ && this->store_->save("riego_act", raw))
    this->irrigation_active_saved_ = raw;
  if (!ir.running() && raw == this->irrigation_active_saved_) this->irrigation_active_id_ = 0;
}

}  // namespace cp
