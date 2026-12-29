// Rutas de atajos y de manual de la API: shortcuts, shortcut, shortcut/stop, manual, manual/extend y auto.
// api_ las prueba despues de api_general_; cada una compara metodo y path exactos.
#include "master.h"
#include "master_internal.h"
#include "clock.h"
#include "signal_table.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cp {

using namespace detail;

ConfigurationResult detail::update_shortcuts(JsonObjectConst req, std::vector<SavedShortcut> &shortcuts,
                                             ShortcutsConfigurationEffects &effects,
                                             const std::vector<SavedShortcut> &keep) {
  std::string error;
  std::vector<SavedShortcut> list;
  // Los destinos pueden desaparecer: level se conserva y Room solo lo aplica a luces regulables.
  if (!read_shortcuts(req, list, error)) return {400, error};
  for (const auto &hidden : keep)
    if (list.size() < kMaxShortcuts && std::none_of(list.begin(), list.end(), [&](const SavedShortcut &s) { return s.id == hidden.id; }))
      list.push_back(hidden);
  shortcuts = std::move(list);
  effects.persist_shortcuts();
  return {};
}

void Master::ShortcutsConfigurationAdapter::persist_shortcuts() { this->master_.api_save_(this->context_, "shortcuts"); }

ApiResponse Master::order_manual_(JsonObjectConst req, const WallTime &wall, uint32_t now_ms) {
  const std::string output = req["output"].is<const char *>() ? req["output"].as<const char *>() : "";
  if (output.empty() || !req["on"].is<bool>())
    return this->error_(400, "faltan output y on");
  if ((req["on"].as<bool>() && this->room_.output_paused(output)) ||
      (!req["on"].as<bool>() && this->room_.output_forced_on(output))) return this->error_(409, "salida pausada por atajo");
  // Una salida sin equipo confirmado no existe para el manual: no queda registrada como fantasma.
  const Device *device = nullptr;
  const EntityLink *link = nullptr;
  if (!this->registry_.link_for_key(output, device, link)) return this->error_(404, "no existe esa salida");
  bool climate = false;
  if (!this->gateway_.output_link(*device, *link, climate)) return this->error_(404, "no existe esa salida");
  if (req["on"].as<bool>() && !link_available(*device, *link))
    return this->error_(409, "salida ausente o marcada No la uso");
  // minutes ausente = sin plazo. Presente y que no sea número (texto, bool, null) = 400; antes quedaba en 0, o sea sin plazo.
  const bool minutes_ok = req["minutes"].isUnbound() || (req["minutes"].is<float>() && !req["minutes"].is<bool>());
  const float minutes = req["minutes"].is<float>() ? req["minutes"].as<float>() : 0.0f;
  if (!minutes_ok || !std::isfinite(minutes) || minutes < 0.0f || minutes > 10080.0f)
    return this->error_(400, "minutos no válidos");
  const uint32_t duration_ms = static_cast<uint32_t>(std::lround(minutes * 60000.0f));
  if (minutes > 0.0f && duration_ms == 0)
    return this->error_(400, "duración menor que 1 ms");
  const bool on = req["on"].as<bool>();
  // CO2 ON sólo con plazo: 0 < minutes <= 5. OFF no tiene plazo.
  if (on && this->room_.is_co2_output(output) && (duration_ms == 0 || duration_ms > kGasMaxOnMs))
    return this->error_(400, "CO2: sólo con plazo, hasta 5 min");
  const std::string mode = req["mode"].is<const char *>() ? req["mode"].as<const char *>() : "";
  const float temp = req["temp"].is<float>() ? req["temp"].as<float>() : NAN;
  // Rango plausible de cp_core (signal_table.h): una temperatura fuera de ahí es un error de entrada.
  if (std::isfinite(temp) && (temp < kTempMinC || temp > kTempMaxC))
    return this->error_(400, "temperatura fuera de rango");
  if (climate && on && ((mode != "cool" && mode != "heat") || !std::isfinite(temp)))
    return this->error_(400, "un aire se prende en frío o calor, con temperatura");
  if (this->room_.irrigation_controls_output(output))
    return this->error_(409, "la secuencia de riego controla esta salida; usar Parar riego");
  // Fuera de la secuencia, bomba y válvulas igual exigen plazo: sin él quedan prendidas hasta un OFF.
  if (on && duration_ms == 0 && this->room_.is_irrigation_output(output))
    return this->error_(400, "riego: sólo con plazo");
  if (!req["level"].isNull() && (!req["level"].is<float>() || req["level"].is<bool>() ||
      !std::isfinite(req["level"].as<float>()) || req["level"].as<float>() < 0 || req["level"].as<float>() > 100))
    return this->error_(400, "level debe ser un número entre 0 y 100");
  std::string aire_output;
  if (this->aire_equipment_(aire_output, true) && output == aire_output) {
    if (!on && duration_ms == 0) {
      if (!this->set_aire_forced_off_(true, now_ms)) return this->error_(500, "no se pudo guardar el apagado forzado");
      return ApiResponse{200, R"({"ok":true})"};
    }
    if (this->settings_.aire.forced_off) return this->error_(409, "quitar el apagado forzado en Aire");
  }
  const float level = req["level"].is<float>() ? req["level"].as<float>() : NAN;
  if (const char *blocked = this->room_.manual(output, on, now_ms, duration_ms, mode, temp, level,
                                              req["mode"].is<const char *>(), &wall))
    return this->error_(409, blocked);
  {
    // El reclamo manual queda en el log aunque no salga orden (la salida ya estaba así): sin esto no hay rastro.
    JsonDocument ev; ev["output"] = output; ev["op"] = on ? "on" : "off";
    if (duration_ms > 0) ev["minutes"] = minutes; else ev["minutes"] = nullptr;
    if (std::isfinite(level)) ev["level"] = level;
    if (!mode.empty()) ev["mode"] = mode;
    if (std::isfinite(temp)) ev["temp"] = temp;
    this->event_("manual", to_json(ev), req["actor"] | "web", wall, now_ms);
  }
  return ApiResponse{200, R"({"ok":true})"};
}

std::optional<ApiResponse> Master::api_manual_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] std::string &error = c.error;
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };
  if (get && path == "/cp/api/shortcuts") {
    JsonDocument doc; write_shortcuts(doc.to<JsonObject>(), visible_shortcuts(this->shortcuts_, this->room_)); return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/shortcuts") {
    ShortcutsConfigurationAdapter configuration(*this, c);
    const auto result = update_shortcuts(req, this->shortcuts_, configuration, hidden_shortcuts(this->shortcuts_, this->room_));
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  if (post && path == "/cp/api/shortcut/stop") {
    this->shortcut_until_ = 0; this->shortcut_end_set_ = false;
    this->update_shortcut_(wall, now_ms);
    this->room_.tick(wall, now_ms);
    if (!this->save_shortcut_()) return this->error_(503, "atajo terminado en RAM; no se pudo persistir");
    this->event_("shortcut", "Stop", req["actor"] | "web", wall, now_ms);
    return ok();
  }
  if (post && path == "/cp/api/shortcut") {
    if (!req["id"].is<const char *>() || !valid_device_key(req["id"].as<std::string>()))
      return this->error_(400, "id de atajo inválido");
    const std::string id = req["id"].as<std::string>();
    const auto found = std::find_if(this->shortcuts_.begin(), this->shortcuts_.end(),
        [&](const SavedShortcut &shortcut) { return shortcut.id == id; });
    if (found == this->shortcuts_.end()) return this->error_(404, "no existe ese atajo");
    // Guardar acepta un atajo incompleto; activarlo no. Se valida antes de tocar RAM o persistencia.
    const std::string problema = this->room_.shortcut_problem(found->actions);
    if (!problema.empty()) return this->error_(400, "atajo no activable: " + problema);
    if (this->shortcut_until_ == std::numeric_limits<int64_t>::max())
      return this->error_(409, "registro de atajo ilegible; usar Stop primero");
    if (!wall.valid || wall.est || wall.epoch_s < 0 || wall.epoch_s > std::numeric_limits<int64_t>::max() - 86400)
      return this->error_(409, "falta hora válida");
    // Pasar por vacío suelta también los reclamos si se vuelve a arrancar el mismo id.
    this->room_.set_shortcut("", "", {}, now_ms);
    this->shortcut_ = *found;
    this->shortcut_until_ = wall.epoch_s + static_cast<int64_t>(found->minutes) * 60;
    this->shortcut_end_ms_ = now_ms + static_cast<uint32_t>(found->minutes) * 60000U;
    this->shortcut_end_set_ = true;
    this->update_shortcut_(wall, now_ms);
    this->room_.tick(wall, now_ms);
    if (!this->save_shortcut_()) return this->error_(503, "atajo activo en RAM; no se pudo persistir");
    this->event_("shortcut", this->shortcut_.name, req["actor"] | "web", wall, now_ms);
    JsonDocument result; result["ok"] = true; result["until_epoch"] = this->shortcut_until_;
    return ApiResponse{200, to_json(result)};
  }
  // ---- manual y riego ----
  if (post && path == "/cp/api/manual/extend") {
    const std::string key = req["key"].is<const char *>() ? req["key"].as<const char *>() : "";
    if (key.empty()) return this->error_(400, "falta key");
    if (this->room_.irrigation_controls_output(key))
      return this->error_(409, "la secuencia de riego controla esta salida; usar Parar riego");
    const float minutes = req["minutes"].is<float>() ? req["minutes"].as<float>() : NAN;
    if (!std::isfinite(minutes) || minutes < 0.0f || minutes > 10080.0f || req["minutes"].is<bool>())
      return this->error_(400, "minutos no válidos");
    const uint32_t extra_ms = static_cast<uint32_t>(std::lround(minutes * 60000.0f));
    if (minutes > 0.0f && extra_ms == 0) return this->error_(400, "duración menor que 1 ms");
    const auto result = this->room_.manual_extend(key, now_ms, extra_ms);
    if (result == ManualExtend::PAUSED) return this->error_(409, "salida pausada por atajo");
    if (result == ManualExtend::NO_TIMED_MANUAL) return this->error_(409, "no hay manual temporizado activo");
    if (result == ManualExtend::TOO_LONG) return this->error_(400, "plazo manual fuera de rango");
    if (result == ManualExtend::GAS_LIMIT) return this->error_(400, "CO2: sólo con plazo, hasta 5 min");
    const auto r = this->room_.arbiter().resolve(key);
    const int64_t remaining_s = (static_cast<int64_t>(r.duration_ms) - ms_since(r.since_ms, now_ms) + 999) / 1000;
    {
      JsonDocument ev; ev["output"] = key; ev["op"] = "extend"; ev["minutes"] = minutes; ev["remaining_s"] = remaining_s;
      this->event_("manual", to_json(ev), req["actor"] | "web", wall, now_ms);
    }
    JsonDocument doc;
    doc["ok"] = true;
    doc["key"] = key;
    doc["manual_remaining_s"] = remaining_s;
    if (wall.valid) doc["manual_until_s"] = wall.epoch_s + remaining_s;
    else doc["manual_until_s"] = nullptr;
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/manual") {
    const ApiResponse result = this->order_manual_(req, wall, now_ms);
    if (result.status != 200) return result;
    const std::string output = req["output"].as<std::string>();
    const bool on = req["on"].as<bool>();
    this->forget_saved_manual_(output, now_ms);
    if (this->light_cut_output_(output)) {
      if (!on) this->latch_light_maintenance_();
      else this->clear_light_maintenance_();
    }
    return ok();
  }
  if (post && path == "/cp/api/auto") {
    const std::string output = req["output"].is<const char *>() ? req["output"].as<const char *>() : "";
    if (output.empty())
      return this->error_(400, "falta output");
    if (this->room_.irrigation_controls_output(output))
      return this->error_(409, "la secuencia de riego controla esta salida; usar Parar riego");
    std::string aire_output;
    if (this->settings_.aire.forced_off && this->aire_equipment_(aire_output, true) && output == aire_output &&
        !this->set_aire_forced_off_(false, now_ms))
      return this->error_(500, "no se pudo guardar el fin del apagado forzado");
    this->room_.manual_release(output);
    this->forget_saved_manual_(output, now_ms);
    {
      JsonDocument ev; ev["output"] = output; ev["op"] = "auto";
      this->event_("manual", to_json(ev), req["actor"] | "web", wall, now_ms);
    }
    return ok();
  }
  return std::nullopt;
}

}  // namespace cp
