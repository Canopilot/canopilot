// Manuales sin plazo: el Store («manuales») guarda siempre los vigentes, así soltarlos por cualquier vía los saca del
// disco. Al arrancar vuelven por el mismo camino que POST /manual, con sus mismas barreras.
#include "master.h"
#include "master_internal.h"

#include <algorithm>
#include <cmath>

namespace cp {

using namespace detail;

namespace {

constexpr const char *kManualsSection = "manuales";
constexpr const char *kManualsUnsaved = "manual-sin-guardar";
constexpr const char *kManualLost = "manual-perdido:";
constexpr uint32_t kManualsRetryMs = 60000;
constexpr const char *kManualsUnread = "no se pudieron leer los manuales guardados; se vuelve a probar cada minuto";

}  // namespace

void Master::load_manuals_() {
  if (this->store_ == nullptr) return;
  this->manuals_saved_ = this->manuals_json_();
  if (!this->read_manuals_()) this->report_config_(kManualsSection, kManualsUnread);
}

// false si el disco no lo deja leer: no se sabe qué hay, así que tampoco se pisa.
bool Master::read_manuals_() {
  std::string raw;
  const StoreRead status = this->store_->read_status(kManualsSection, raw);
  this->manuals_unread_ = status == StoreRead::READ_FAILED;
  if (this->manuals_unread_) return false;
  this->manuals_tried_ = false;
  auto &errors = this->config_errors_;
  errors.erase(std::remove(errors.begin(), errors.end(), std::string(kManualsSection) + ": " + kManualsUnread), errors.end());
  if (status == StoreRead::ABSENT) return true;
  JsonDocument doc;
  bool damaged = deserializeJson(doc, raw) || !doc["manuals"].is<JsonArrayConst>();
  if (!damaged) {
    for (JsonVariantConst item : doc["manuals"].as<JsonArrayConst>()) {
      const std::string output = item["output"].is<const char *>() ? item["output"].as<const char *>() : "";
      if (output.empty() || !item["on"].is<bool>()) damaged = true;
      else this->pending_manuals_[output].set(item);
    }
  }
  // Uno dañado se reescribe en el primer tick: si no, reviviría una orden vieja en otro arranque.
  this->manuals_saved_ = damaged ? "" : raw;
  if (damaged)
    this->report_config_(kManualsSection, "no se pudieron leer todos los manuales guardados; las salidas que faltan siguen en automático");
  return true;
}

std::string Master::manuals_json_() const {
  JsonDocument doc;
  doc["v"] = 1;
  auto list = doc["manuals"].to<JsonArray>();
  const auto live = this->room_.untimed_manuals();
  for (const auto &entry : live) {
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    // El apagado forzado del aire ya se guarda en los ajustes.
    if (entry.first == this->aire_forced_output_ || !this->registry_.link_for_key(entry.first, device, link)) continue;
    const ManualCommand &command = entry.second;
    auto item = list.add<JsonObject>();
    item["device"] = device->id;
    item["entity"] = link->entity;
    item["output"] = entry.first;
    item["role"] = link->role;
    item["on"] = command.on;
    if (command.has_mode) item["mode"] = command.mode;
    if (std::isfinite(command.temp)) item["temp"] = command.temp;
    if (std::isfinite(command.level)) item["level"] = command.level;
  }
  for (const auto &entry : this->pending_manuals_)
    if (!live.count(entry.first)) list.add(entry.second.as<JsonObjectConst>());
  return to_json(doc);
}

void Master::persist_manuals_(uint32_t now_ms) {
  if (this->store_ == nullptr || !this->manuals_saved_ || this->manuals_unread_) return;
  const std::string current = this->manuals_json_();
  if (current != *this->manuals_saved_) {
    if (this->manuals_failed_ms_ && ms_since(*this->manuals_failed_ms_, now_ms) < kManualsRetryMs) return;
    if (!this->store_->save(kManualsSection, current)) {
      this->manuals_failed_ms_ = now_ms;
      this->room_.alerts().raise(kManualsUnsaved, "No se pudieron guardar los manuales: si el master reinicia, puede faltar uno o volver uno ya soltado", now_ms);
      return;
    }
    this->manuals_saved_ = current;
  }
  if (!this->manuals_failed_ms_) return;
  this->manuals_failed_ms_.reset();
  this->room_.alerts().clear(kManualsUnsaved, now_ms);
}

// Antes del primer tick de la sala, así nada se apaga por «sin dueño», y después del atajo en curso, que suelta los
// reclamos de sus salidas al activarse. Una luz espera la hora confiable; lo que se rechaza no se reintenta.
void Master::restore_manuals_(const WallTime &wall, uint32_t now_ms) {
  if (this->manuals_unread_ && ms_since(this->manuals_read_ms_, now_ms) >= kManualsRetryMs) {
    this->manuals_read_ms_ = now_ms;
    this->read_manuals_();
  }
  const bool first = !this->manuals_tried_;
  this->manuals_tried_ = true;
  if (this->pending_manuals_.empty()) return;
  this->room_.alerts().set_time(wall);
  for (auto it = this->pending_manuals_.begin(); it != this->pending_manuals_.end();) {
    const std::string output = it->first;
    const JsonObjectConst saved = it->second.as<JsonObjectConst>();
    const bool on = saved["on"] | false;
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    std::string why;
    if (!this->registry_.link_for_key(output, device, link)) {
      if (first) why = "no existe esa salida";  // después del primer intento, la quitaron mientras esperaba la hora
    } else if (device->id != (saved["device"] | "") || link->entity != (saved["entity"] | "")) {
      why = "la salida ahora es de otro equipo";
    } else if (link->role != (saved["role"] | "")) {
      why = "la salida cambió de función";
    } else if (on && (this->room_.light_order_waits_time(output, wall) ||
                      (link_present(*device, *link) && !link_available(*device, *link)))) {
      ++it;  // falta la hora o el inventario del nodo
      continue;
    } else if (on || !this->light_cut_output_(output) || this->room_settings_.light_maintenance) {
      JsonDocument request;
      for (const char *field : {"output", "on", "mode", "temp", "level"}) request[field] = saved[field];
      request["actor"] = "arranque";
      const ApiResponse result = this->order_manual_(request.as<JsonObjectConst>(), wall, now_ms);
      if (result.status != 200) {
        JsonDocument body;
        deserializeJson(body, result.body);
        why = body["error"] | "orden rechazada";
      }
    }  // un OFF de luz sin mantenimiento ya se había soltado al reanudar
    if (!why.empty())
      this->room_.alerts().raise(kManualLost + output, this->room_.alerts().display_name(output) + " no volvió a manual (" +
                                 (on ? "prendido" : "apagado") + ") al reiniciar el master: " + why, now_ms);
    it = this->pending_manuals_.erase(it);
  }
}

void Master::forget_saved_manual_(const std::string &output, uint32_t now_ms) {
  // Con el archivo sin leer, esta orden manda sobre lo guardado: si sigue sin leerse, se reescribe con lo vigente.
  if (this->manuals_unread_ && !this->read_manuals_()) this->discard_saved_manuals_();
  this->pending_manuals_.erase(output);
  this->room_.alerts().clear(kManualLost + output, now_ms);
}

void Master::discard_saved_manuals_() {
  this->pending_manuals_.clear();
  if (!this->manuals_unread_) return;
  this->manuals_unread_ = false;
  this->manuals_saved_ = "";
}

}  // namespace cp
