// Consigna del aire: el master junta lo que AireSetpoint mira (canopy, puerta, franja, objetivo de la fase y la
// consigna del nodo), manda lo que pide (number/Consigna y el ON del switch) y levanta sus avisos.

#include <algorithm>
#include <cstdio>

#include "master.h"
#include "master_internal.h"

namespace cp {

namespace {
constexpr const char *kAireSetpointEntity = "number/Consigna";
constexpr const char *kAireProtocolEntity = "select/Protocolo";
constexpr const char *kAireTypeEntity = "select/Tipo";
constexpr const char *kAireModeEntity = "select/Modo";
constexpr const char *kAireSearchEntity = "text_sensor/Candidatos";
constexpr const char *kAireCancelEntity = "button/Cancelar";
constexpr const char *kAireCool = "Frío";
constexpr const char *kAireEmergencyAlert = "aire:emergencia";
constexpr const char *kAireAlarmAlert = "aire:alarma";
constexpr const char *kAireNoResponseAlert = "aire:sin_respuesta";
constexpr const char *kAireNoCanopyAlert = "aire:sin_canopy";
constexpr const char *kAireLostAlert = "aire:no_obedece";
constexpr const char *kAireSeveralAlert = "aire:varios";
constexpr const char *kAireNoProtocol = "Sin elegir";  // lo que informa el nodo sin protocolo grabado
// Cambiar el protocolo en el asistente también lo deja sin confirmar un rato: el aviso espera esto.
constexpr uint32_t kAireLostGraceMs = 2U * 60U * 1000U;
// Al reconectar, el volcado del nodo puede llegar sin el protocolo: falta el dato, no lo perdió.
constexpr uint32_t kAireUnreportedGraceMs = 10U * 60U * 1000U;

// Un nodo Clima: dado de alta como clima, o anunciado como cp-clima (el nombre de la receta).
bool clima_device(const Device &d) {
  return d.kind == "clima" || d.name == "cp-clima" || d.name.compare(0, 9, "cp-clima-") == 0;
}

std::string grados(float value, bool unit = true, int precision = 1) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%.*f", precision, static_cast<double>(value));
  std::string s(buf);
  if (s.find('.') != std::string::npos) {
    s.resize(s.find_last_not_of('0') + 1);
    if (s.back() == '.') s.pop_back();
  }
  std::replace(s.begin(), s.end(), '.', ',');
  return unit ? s + " °C" : s;
}

void number_or_null(JsonObject out, const char *key, float value) {
  if (std::isfinite(value)) out[key] = value;
  else out[key] = nullptr;
}

const DeviceGateway::Setting *aire_setting(const DeviceGateway &gateway, const Device &d, const char *entity) {
  return gateway.setting_of(d.id, entity);
}

const DeviceGateway::Diagnostic *aire_search(const DeviceGateway &gateway, const Device &d) {
  const auto *diagnostics = gateway.diagnostics_of(d.id);
  if (!diagnostics) return nullptr;
  const auto it = diagnostics->find(kAireSearchEntity);
  return it == diagnostics->end() ? nullptr : &it->second;
}

bool aire_searching(const DeviceGateway::Diagnostic *search) {
  if (!search) return false;
  JsonDocument data;
  return !deserializeJson(data, search->value) && data["estado"] == "running";
}

// Por dónde se le habla al aire de esta salida; NONE si la salida no es un aire (aire_output).
AireVia aire_via(const Device &device, const std::string &entity) {
  if (!aire_output(device, entity)) return AireVia::NONE;
  if (device.driver == DriverKind::ESPHOME) return entity == "switch/Aire" ? AireVia::NODE : AireVia::CLIMATE;
  return device.driver == DriverKind::TASMOTA ? AireVia::IRHVAC : AireVia::NONE;
}

// Límites y paso de la consigna: los del number del nodo o los que informó el climate/ (NaN sin dato).
AireSetpointRange aire_range(const DeviceGateway &gateway, const Device &device, const DeviceRegistry &registry,
                             const std::string &output, AireVia via) {
  float min_c = NAN, max_c = NAN, step_c = NAN;
  if (via == AireVia::NODE) {
    if (const auto *setting = aire_setting(gateway, device, kAireSetpointEntity)) {
      min_c = setting->min;
      max_c = setting->max;
      step_c = setting->step;
    }
  } else if (via == AireVia::CLIMATE) {
    const Device *owner = nullptr;
    const EntityLink *link = nullptr;
    if (registry.link_for_key(output, owner, link)) gateway.climate_limits(device.id, link->entity, min_c, max_c, step_c);
    // El climate/ de ESPHome redondea a múltiplos de su paso: un límite que no cae en el paso se corre hacia adentro
    // (16,5 de a 1 pide 17), así la grilla no arranca en un medio grado que el equipo no tiene.
    if (std::isfinite(step_c) && step_c > 0.0f) {
      if (std::isfinite(min_c)) min_c = std::ceil(min_c / step_c - 0.0001f) * step_c;
      if (std::isfinite(max_c)) max_c = std::floor(max_c / step_c + 0.0001f) * step_c;
    }
  }
  return aire_setpoint_range(min_c, max_c, step_c);
}

bool aire_matches(const DeviceGateway &gateway, const Device &device, const AireEquipment &saved) {
  if (device.id != saved.device) return false;
  const auto *protocol = aire_setting(gateway, device, kAireProtocolEntity);
  const auto *type = aire_setting(gateway, device, kAireTypeEntity);
  return protocol && type && protocol->selected == saved.protocol && type->selected == saved.type;
}
}  // namespace

std::vector<std::string> Master::aire_points_() const {
  if (!this->settings_.aire.points.empty()) return this->settings_.aire.points;
  // De fábrica, la media del canopy: los puntos de temperatura de los nodos Clima.
  std::vector<std::string> points;
  for (const auto &d : this->registry_.devices()) {
    if (d.status != DeviceStatus::CONFIRMED || !clima_device(d)) continue;
    for (const auto &l : d.links)
      if (l.key.size() > 5 && l.key.compare(l.key.size() - 5, 5, "/temp") == 0)
        points.push_back(l.key.substr(0, l.key.size() - 5));
  }
  std::sort(points.begin(), points.end());
  points.erase(std::unique(points.begin(), points.end()), points.end());
  return points;
}

const Device *Master::aire_equipment_(std::string &output, bool allow_unseen, AireVia *via) const {
  if (via) *via = AireVia::NONE;
  const auto &roles = this->room_.config().roles;
  const auto aire = roles.find("aire");
  if (aire == roles.end()) return nullptr;
  const Device *best = nullptr;
  AireVia best_via = AireVia::NONE;
  std::string best_key;
  for (const auto &key : aire->second) {
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    if (!this->registry_.link_for_key(key, device, link) || device->status != DeviceStatus::CONFIRMED) continue;
    const AireVia v = aire_via(*device, link->entity);
    // Manda el nodo, después el climate, después el IRHVAC; entre iguales, el primero.
    if (v == AireVia::NONE || (best && static_cast<int>(v) >= static_cast<int>(best_via))) continue;
    best = device;
    best_via = v;
    best_key = key;
  }
  // Antes de que el nodo conteste (sin number/Consigna) se reconoce por su salida; los otros no lo reemplazan.
  if (!best || (best_via == AireVia::NODE && !allow_unseen && !aire_setting(this->gateway_, *best, kAireSetpointEntity)))
    return nullptr;
  output = best_key;
  if (via) *via = best_via;
  return best;
}

// El aire del módulo no es de ningún ambiente: siempre prendido, el master sólo mueve la consigna, y la sala no lo
// apaga por «sin dueño». Se fija antes del despacho de la sala (también en el primer tick) y se reconoce por su salida:
// mientras el nodo Aire reinventaría todavía no volvió su number/Consigna, y sin él la sala le mandaba OFF y step_aire_
// el ON en el mismo tick.
void Master::refresh_aire_modulo_() {
  std::string output;
  this->aire_equipment_(output, true);
  this->room_.set_aire_modulo(output);
}

// Hay una salida con rol aire en un equipo confirmado, aunque no haya contestado todavía.
bool Master::aire_role_linked_() const { return !this->aire_role_keys_().empty(); }

std::vector<std::string> Master::aire_role_keys_() const {
  std::vector<std::string> keys;
  const auto &roles = this->room_.config().roles;
  const auto aire = roles.find("aire");
  if (aire == roles.end()) return keys;
  for (const auto &key : aire->second) {
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    if (this->registry_.link_for_key(key, device, link) && device->status == DeviceStatus::CONFIRMED &&
        aire_via(*device, link->entity) != AireVia::NONE)
      keys.push_back(key);
  }
  return keys;
}

void Master::apply_aire_forced_off_(uint32_t now_ms) {
  std::string output;
  AireVia via = AireVia::NONE;
  const Device *device = this->settings_.aire.forced_off ? this->aire_equipment_(output, true, &via) : nullptr;
  if (output != this->aire_forced_output_) {
    if (!this->aire_forced_output_.empty()) this->room_.manual_release(this->aire_forced_output_);
    this->aire_forced_output_.clear();
    this->aire_cancel_ms_.reset();
  }
  if (!device) return;

  // Se encola antes de que Room emita el OFF. Si el barrido sigue activo, se vuelven a pedir los dos en orden.
  if (via != AireVia::NODE || !aire_searching(aire_search(this->gateway_, *device))) {
    this->aire_cancel_ms_.reset();
  } else if (!this->aire_cancel_ms_ || ms_since(*this->aire_cancel_ms_, now_ms) >= kAireRetryMs) {
    HttpRequest request;
    std::string error;
    if (this->gateway_.build_setting(device->id, kAireCancelEntity, 1.0, request, error) == 0) {
      this->outbox_.push_back(std::move(request));
      this->room_.forget_sent(output);
      this->aire_cancel_ms_ = now_ms;
    }
  }
  if (this->aire_forced_output_.empty() && !this->room_.output_forced_on(output)) {
    this->room_.manual(output, false, now_ms);
    this->aire_forced_output_ = output;
  }
}

bool Master::set_aire_forced_off_(bool forced_off, uint32_t now_ms) {
  bool &saved = this->settings_.aire.forced_off;
  if (forced_off == saved) return true;
  saved = forced_off;
  if (!this->save_("settings")) {
    saved = !forced_off;
    return false;
  }
  this->apply_aire_forced_off_(now_ms);
  return true;
}

std::optional<ApiResponse> Master::validate_aire_fixed_(JsonObjectConst req, const AireSetpointConfig &next) {
  const bool fixed = next.mode == AireMode::FIXED;
  const bool entering_fixed = fixed && this->settings_.aire.active_mode() != AireMode::FIXED;
  if (!entering_fixed && req["fixed_day_c"].isUnbound() && req["fixed_night_c"].isUnbound()) return std::nullopt;

  std::string output;
  AireVia via = AireVia::NONE;
  const Device *device = fixed ? this->aire_equipment_(output, false, &via) : nullptr;
  const auto range = device ? aire_range(this->gateway_, *device, this->registry_, output, via)
                            : aire_setpoint_range(NAN, NAN, NAN);
  for (const auto &field : {std::make_pair("fixed_day_c", next.fixed_day_c),
                            std::make_pair("fixed_night_c", next.fixed_night_c)}) {
    if (!entering_fixed && req[field.first].isUnbound()) continue;
    if (!std::isfinite(field.second)) continue;  // null en una configuración anterior
    if (fixed && !range.accepts(field.second))
      return this->error_(400, "Este equipo admite de " + grados(range.min_c, false, 3) + " a " + grados(range.max_c, true, 3) +
                          ", de a " + grados(range.step_c, true, 3), std::string("aire.") + field.first);
    if (!fixed && (field.second < kAireFloorC || field.second > kAireMaxC))
      return this->error_(400, std::string("aire.") + field.first + " fuera de rango", std::string("aire.") + field.first);
  }
  return std::nullopt;
}

ApiResponse Master::confirm_aire_equipment_(JsonObjectConst req, const WallTime &wall, uint32_t now_ms) {
  const std::string id = req["device"] | "";
  const std::string protocol = req["protocol"] | "";
  const std::string type = req["type"] | "";
  std::string output;
  AireVia via = AireVia::NONE;
  const Device *device = this->aire_equipment_(output, false, &via);
  if (device && device->id == id && via == AireVia::IRHVAC) return this->save_irhvac_vendor_(id, protocol, wall);
  if (id.empty() || protocol.empty() || protocol == "Sin elegir" || protocol.size() > 96 ||
      (type != "Frío" && type != "Frío y calor") || !req["tested"].is<bool>() || !req["tested"].as<bool>())
    return this->error_(400, "elegir un protocolo y confirmar que el aire respondió a la prueba");
  if (!device || device->id != id || via != AireVia::NODE)
    return this->error_(409, "asignar el rol Aire a la salida del nodo en Equipos");
  const auto *search = aire_search(this->gateway_, *device);
  if (!search || this->room_.alerts().device_silent(id, now_ms))
    return this->error_(409, "el asistente del nodo no está disponible: revisar su conexión");
  if (aire_searching(search)) return this->error_(409, "detener la búsqueda antes de guardar");
  AireEquipment saved{id, protocol, type, wall.valid ? wall.epoch_s : 0};
  if (!aire_matches(this->gateway_, *device, saved))
    return this->error_(409, "el nodo todavía no confirma ese protocolo y tipo: revisarlos y volver a probar");
  auto &equipment = this->settings_.aire.equipment;
  AireEquipment previous = std::move(equipment);
  equipment = std::move(saved);
  if (!this->save_("settings")) {
    equipment = std::move(previous);
    return this->error_(500, "no se pudo guardar el equipo: volver a intentar");
  }
  return ApiResponse{200, R"({"ok":true})"};
}

// La marca de un Tasmota IR: sin asistente ni prueba (el emisor no informa nada); sólo una de IRremoteESP8266.
ApiResponse Master::save_irhvac_vendor_(const std::string &id, const std::string &vendor, const WallTime &wall) {
  if (!irhvac_vendor_known(vendor)) return this->error_(400, "elegir la marca del aire de la lista");
  auto &equipment = this->settings_.aire.equipment;
  AireEquipment previous = equipment;
  // El tipo no cambia nada en un IRHVAC (prende siempre en frío): queda «Frío», el que valida lo guardado.
  equipment = AireEquipment{id, vendor, "Frío", wall.valid ? wall.epoch_s : 0};
  if (!this->save_("settings")) {
    equipment = std::move(previous);
    return this->error_(500, "no se pudo guardar el equipo: volver a intentar");
  }
  this->gateway_.set_irhvac_vendor(id, vendor);
  return ApiResponse{200, R"({"ok":true})"};
}

void Master::load_aire_learning_() {
  std::string raw;
  if (!this->store_ || !this->store_->load("aire_learn", raw)) return;
  JsonDocument saved;
  if (deserializeJson(saved, raw) || saved["v"] != 1 || !saved["entries"].is<JsonArrayConst>()) return;
  std::vector<AireSetpoint::LearnedError> entries;
  for (JsonObjectConst item : saved["entries"].as<JsonArrayConst>()) {
    const std::string franja = item["franja"] | "";
    if ((franja != "dia" && franja != "noche") || !item["setpoint_c"].is<float>() ||
        !item["error_c"].is<float>() || !item["target_c"].is<float>() || !item["measured_at"].is<int64_t>()) continue;
    const float setpoint = item["setpoint_c"].as<float>();
    const float error = item["error_c"].as<float>();
    const float target = item["target_c"].as<float>();
    const int64_t measured = item["measured_at"].as<int64_t>();
    if (!std::isfinite(setpoint) || !std::isfinite(error) || !std::isfinite(target) || measured <= 0) continue;
    entries.push_back({franja == "dia" ? AireFranja::DAY : AireFranja::NIGHT, setpoint, error, target, measured});
  }
  this->aire_.restore_learning(std::move(entries));
}

void Master::save_aire_learning_() {
  if (!this->store_ || !this->aire_.learning_dirty()) return;
  JsonDocument saved;
  saved["v"] = 1;
  auto entries = saved["entries"].to<JsonArray>();
  for (const auto &entry : this->aire_.learned_errors()) {
    auto item = entries.add<JsonObject>();
    item["franja"] = to_string(entry.franja);
    item["setpoint_c"] = entry.setpoint_c;
    item["error_c"] = entry.error_c;
    item["target_c"] = entry.target_c;
    item["measured_at"] = entry.measured_at;
  }
  if (!saved.overflowed() && this->store_->save("aire_learn", detail::to_json(saved))) this->aire_.learning_saved();
}

AireIdle Master::aire_assistant_(const Device &device) const {
  const auto *search = aire_search(this->gateway_, device);
  if (aire_searching(search)) return AireIdle::SEARCHING;
  return (search || aire_setting(this->gateway_, device, kAireTypeEntity)) &&
                 !aire_matches(this->gateway_, device, this->settings_.aire.equipment)
             ? AireIdle::SETUP
             : AireIdle::NONE;
}

void Master::step_aire_(const WallTime &wall, uint32_t now_ms) {
  const bool was_emergency = this->aire_.emergency();
  const bool was_alarm = this->aire_.alarm();
  this->aire_output_.clear();
  this->aire_device_.clear();
  this->aire_in_ = AireSetpointInput{};
  this->aire_in_.now_ms = now_ms;
  this->aire_in_.epoch_s = wall.valid && !wall.est ? wall.epoch_s : 0;
  AireIdle idle = AireIdle::NONE;
  const bool persisted_off = this->settings_.aire.forced_off;
  AireVia via = AireVia::NONE;
  const Device *device = this->aire_equipment_(this->aire_output_, persisted_off, &via);
  this->aire_via_ = via;
  // La marca del IRHVAC es la que se eligió en la página Aire para ese Tasmota (settings.aire.equipment).
  if (device && via == AireVia::IRHVAC) {
    const AireEquipment &eq = this->settings_.aire.equipment;
    this->gateway_.set_irhvac_vendor(device->id, eq.device == device->id ? eq.protocol : "");
  }
  // El aire del módulo (no es de ningún ambiente) lo fija tick() antes del despacho: refresh_aire_modulo_().
  if (device) {
    this->aire_device_ = device->id;
    this->aire_in_.outlet_c = this->aire_outlet_(*device, now_ms);
    if (via == AireVia::NODE) {
      if (const auto *setting = aire_setting(this->gateway_, *device, kAireSetpointEntity)) {
        this->aire_in_.have_setpoint = std::isfinite(setting->value);
        this->aire_in_.setpoint_c = setting->value;
        this->aire_in_.device_min_c = setting->min;
        this->aire_in_.device_max_c = setting->max;
        this->aire_in_.device_step_c = setting->step;
      }
    } else {
      // Un aire por IR sin nodo Aire: la consigna es la que informa el climate/ o, en un IRHVAC, la última orden
      // (estado asumido: el equipo no contesta).
      const OutputReport r = via == AireVia::CLIMATE ? this->room_.reported_state(this->aire_output_, now_ms)
                                                     : this->room_.last_reported_state(this->aire_output_);
      this->aire_in_.have_setpoint = r.has_temp && std::isfinite(r.temp);
      this->aire_in_.setpoint_c = this->aire_in_.have_setpoint ? r.temp : NAN;
      const auto range = aire_range(this->gateway_, *device, this->registry_, this->aire_output_, via);
      this->aire_in_.device_min_c = range.min_c;
      this->aire_in_.device_max_c = range.max_c;
      this->aire_in_.device_step_c = range.step_c;
    }
  }
  AireSetpointInput &in = this->aire_in_;
  in.temp_c = this->aire_canopy_(now_ms);
  in.have_temp = std::isfinite(in.temp_c);
  in.door_open = this->room_.door_open(now_ms);
  const Light &lighting = this->room_.light();
  const LightState light = lighting.mode() == LightMode::SCHEDULE ? lighting.scheduled_state(wall) : lighting.state();
  in.franja = light == LightState::ON ? AireFranja::DAY : light == LightState::OFF ? AireFranja::NIGHT
                                                                                  : AireFranja::UNKNOWN;
  const Phase phase = this->room_.phases().climate_phase(this->room_.phases().active(), this->room_.config().leaf_offset_c);
  const int32_t ramp_day = this->room_.ramp_day(phase, wall);
  const float day_target = phase_setpoint(phase, true, ramp_day).temp_c;
  const float night_target = phase_setpoint(phase, false, ramp_day).temp_c;
  this->aire_.validate_learning(AireFranja::DAY, day_target, in.epoch_s);
  this->aire_.validate_learning(AireFranja::NIGHT, night_target, in.epoch_s);
  const float target = in.franja == AireFranja::DAY ? day_target
                     : in.franja == AireFranja::NIGHT ? night_target : NAN;
  in.target_c = std::isfinite(target) && target > 0.0f ? target : NAN;
  this->aire_humidity_(in);
  // Forzar apagado = una orden manual OFF en la salida del aire (botón de la página Aire). Es la única forma de que
  // quede apagado: el master no le manda nada más, ni consigna ni ON, ni siquiera en una emergencia.
  // Gana sobre todo lo demás, también sobre Manual, para que la página muestre Soltar.
  bool forced_off = false, manual_on = false;
  if (device)
    for (const auto &v : this->room_.output_views(now_ms))
      if (v.key == this->aire_output_ && v.manual) (v.on ? manual_on : forced_off) = true;
  if (persisted_off || forced_off) {
    idle = AireIdle::FORCED_OFF;
  } else if (!device) {
    idle = this->aire_role_linked_() ? AireIdle::NO_CONTACT : AireIdle::NO_AIRE;
  } else if (this->room_.alerts().device_silent(device->id, now_ms)) {
    // Contestó alguna vez y dejó de hablar: no se le manda consigna ni ON a un nodo que no escucha.
    idle = AireIdle::NO_CONTACT;
  } else if (via == AireVia::NODE) {
    // El asistente (búsqueda y confirmación del protocolo) es del nodo Aire.
    idle = this->aire_assistant_(*device);
  }
  // Un aire ya confirmado que dejó de confirmar su protocolo no obedece: el nodo real lo graba en flash ~70 s después
  // de elegirlo, así que un corte en ese rato lo devuelve en «Sin elegir». Sin el aviso, sólo lo dice la fila de Salidas.
  const AireEquipment &saved = this->settings_.aire.equipment;
  if (idle != AireIdle::SETUP || saved.protocol.empty() || saved.device != this->aire_device_) {
    this->aire_lost_ms_.reset();
  } else {
    const auto *protocol = aire_setting(this->gateway_, *device, kAireProtocolEntity);
    const auto *type = aire_setting(this->gateway_, *device, kAireTypeEntity);
    const bool unreported = !protocol || !type || protocol->selected.empty() || type->selected.empty();
    this->aire_lost_forgot_ = !unreported && protocol->selected == kAireNoProtocol;
    if (!this->aire_lost_ms_ || unreported != this->aire_lost_unreported_) this->aire_lost_ms_ = now_ms;
    this->aire_lost_unreported_ = unreported;
  }
  if (idle != AireIdle::NONE) {
    this->aire_.idle(idle, now_ms);
    // Sin manejar la consigna, la alarma del canopy sigue: es la que avisa que la sala se calienta.
    if (idle != AireIdle::NO_AIRE) this->aire_.watch_alarm(in);
  } else {
    // La sala intenta tenerlo prendido en los tres modos, respetando a quien tomó la salida apagada.
    bool observed_on = false;
    const bool observed_known = this->room_.observed(this->aire_output_, observed_on);
    in.can_send_on = true;
    in.observed_off = observed_known && !observed_on;
    for (const auto &v : this->room_.output_views(now_ms)) {
      if (v.key != this->aire_output_) continue;
      // Alguien con la salida tomada (manual, regla) la tiene apagada a propósito: el master no la prende.
      if (v.owner != "base" && !v.on) in.can_send_on = false;
    }
    // El nodo no le repite nada al split al arrancar: si la orden cambió mientras no transmitía, el split quedó con la
    // vieja. El ON lleva el estado entero (modo, consigna y ventilador).
    const uint32_t boot_ms = device->restarts.empty() ? 0 : device->restarts.back().boot_ms;
    if (via == AireVia::NODE && this->aire_boot_device_ == device->id && this->aire_boot_ms_ != boot_ms)
      this->aire_.resend_on();
    this->aire_boot_device_ = device->id;
    this->aire_boot_ms_ = boot_ms;
    const AireSetpointActions act = this->aire_.step(in);
    if (via == AireVia::NODE) this->send_aire_node_(*device, act, was_emergency, wall, now_ms);
    else this->send_aire_ir_(act, manual_on, was_emergency, wall, now_ms);
  }

  this->save_aire_learning_();
  Alerts &alerts = this->room_.alerts();
  if (this->aire_.emergency() && !was_emergency)
    alerts.raise(kAireEmergencyAlert, this->aire_.last_text() + " Revisar que el aire esté prendido y enfriando.",
                 now_ms, "aire\ncontrol\nemergency_c", this->aire_device_);
  else if (!this->aire_.emergency() && was_emergency)
    alerts.clear(kAireEmergencyAlert, now_ms);
  if (this->aire_.alarm() && !was_alarm) {
    const float hot = this->aire_.emergency_mean(now_ms);
    alerts.raise(kAireAlarmAlert,
                 "Alarma de temperatura: el canopy promedia " + grados(hot) + ". Revisar el aire ahora: que esté prendido, "
                 "en frío y que el equipo enfríe.", now_ms, "aire\ncontrol\nalarm_c", this->aire_device_);
  } else if (!this->aire_.alarm() && was_alarm) {
    alerts.clear(kAireAlarmAlert, now_ms);
  }
  const auto update_idle_alert = [&](AireIdle reason, const char *key, const char *ref) {
    if (this->aire_.idle_reason() == reason) {
      const auto active = alerts.active().find(key);
      if (active == alerts.active().end() || active->second.text != this->aire_.last_text())
        alerts.raise(key, this->aire_.last_text(), now_ms, ref, this->aire_device_);
    } else {
      alerts.clear(key, now_ms);
    }
  };
  update_idle_alert(AireIdle::NO_RESPONSE, kAireNoResponseAlert, "aire\ncontrol\nmin_c");
  update_idle_alert(AireIdle::NO_CANOPY, kAireNoCanopyAlert, "aire\ncontrol");
  if (this->aire_lost_ms_ && ms_since(*this->aire_lost_ms_, now_ms) >=
                                 (this->aire_lost_unreported_ ? kAireUnreportedGraceMs : kAireLostGraceMs)) {
    const std::string text = this->aire_lost_unreported_ ?
        "El aire quedó sin control: el equipo no informa su protocolo hace 10 min. Revisar su WiFi y reiniciarlo." :
        "El aire no obedece: " +
        (this->aire_lost_forgot_ ? "el equipo perdió el protocolo «" + saved.protocol +
                                       "» (pasa si se corta la luz poco después de configurarlo)"
                                 : "el equipo tiene otro protocolo o tipo que el confirmado («" + saved.protocol + "»)") +
        ". Abrir Aire, tocar «Cambiar protocolo» y repetir la prueba.";
    const auto active = alerts.active().find(kAireLostAlert);
    if (active == alerts.active().end() || active->second.text != text)
      alerts.raise(kAireLostAlert, text, now_ms, "aire\ncontrol", this->aire_device_);
  } else {
    alerts.clear(kAireLostAlert, now_ms);
  }
  // Un solo aire por master: el nodo, si no el climate, si no el IRHVAC; los demás quedan sin control (IDEAS: varios
  // aires). El aviso nombra los que quedaron afuera.
  const auto aires = this->aire_role_keys_();
  if (aires.size() > 1) {
    std::string afuera;
    for (const auto &key : aires)
      if (key != this->aire_output_) afuera += (afuera.empty() ? "«" : ", «") + key + "»";
    const std::string text = "Hay " + std::to_string(aires.size()) + " salidas con rol Aire y el master maneja una sola" +
        (this->aire_output_.empty() ? std::string() : " («" + this->aire_output_ + "»)") + ". Quedan sin control: " +
        afuera + ". Sacales el rol Aire en Equipos.";
    const auto active = alerts.active().find(kAireSeveralAlert);
    if (active == alerts.active().end() || active->second.text != text)
      alerts.raise(kAireSeveralAlert, text, now_ms, "aire\ncontrol", this->aire_device_);
  } else {
    alerts.clear(kAireSeveralAlert, now_ms);
  }
}

void Master::send_aire_node_(const Device &device, const AireSetpointActions &act, bool was_emergency,
                             const WallTime &wall, uint32_t now_ms) {
  if (this->aire_.emergency()) {
    const auto *mode = aire_setting(this->gateway_, device, kAireModeEntity);
    if (!mode || mode->selected == kAireCool) this->aire_cool_ms_.reset();
    else if (!was_emergency || !this->aire_cool_ms_ || ms_since(*this->aire_cool_ms_, now_ms) >= kAireRetryMs) {
      HttpRequest request;
      std::string error;
      if (this->gateway_.build_setting(device.id, kAireModeEntity, std::string(kAireCool), request, error) == 0) {
        this->outbox_.push_back(std::move(request));
        this->aire_cool_ms_ = now_ms;
      }
    }
  }
  if (act.set) {
    HttpRequest request;
    std::string error;
    if (this->gateway_.build_setting(device.id, kAireSetpointEntity, act.value, request, error) == 0)
      this->outbox_.push_back(std::move(request));
    else
      this->event_("aire-consigna", "error", error, wall, now_ms);
  }
  if (act.set || !act.text.empty())
    this->event_("aire-consigna", act.set ? grados(act.value) : "", to_string(this->aire_.why()) +
                 std::string(": ") + act.text, wall, now_ms);
  if (act.send_on) {
    Command command;
    command.output = this->aire_output_;
    command.kind = CommandKind::SWITCH;
    command.on = true;
    command.cause = "consigna del aire";
    HttpRequest request;
    std::string reason;
    // Si no puede salir (compresor en sus 3 min, o el inventario del nodo sigue abierto) queda para el próximo paso.
    if (!this->room_.output_waiting_protection(command.output) &&
        this->gateway_.build_command(command, request, &reason)) this->outbox_.push_back(std::move(request));
    else this->aire_.resend_on();
  }
}

// Un aire por IR sin nodo Aire (climate/ o IRHVAC): cada orden lleva todo, prendido, frío y consigna. Prende siempre
// en frío; el modo lo cambia sólo un manual de la página Aire.
void Master::send_aire_ir_(const AireSetpointActions &act, bool manual_on, bool was_emergency, const WallTime &wall,
                           uint32_t now_ms) {
  const AireSetpointInput &in = this->aire_in_;
  const bool emergency = this->aire_.emergency();
  bool cool = false;
  if (emergency) {
    const OutputReport r = this->room_.last_reported_state(this->aire_output_);
    if (!r.has_mode || r.mode == "cool") this->aire_cool_ms_.reset();
    else if (!was_emergency || !this->aire_cool_ms_ || ms_since(*this->aire_cool_ms_, now_ms) >= kAireRetryMs) {
      cool = true;
      this->aire_cool_ms_ = now_ms;
    }
  }
  if (act.set || !act.text.empty())
    this->event_("aire-consigna", act.set ? grados(act.value) : "", to_string(this->aire_.why()) +
                 std::string(": ") + act.text, wall, now_ms);
  // Sin orden propia vigente (arranque, o el volcado de un climate/ que reinició: climate_ir restaura el modo sin
  // transmitir) se repite la última, como hacía el termostato.
  // Lo mismo al soltar un manual o un apagado: el equipo quedó con lo que le mandó el otro.
  const bool held = manual_on || !in.can_send_on;
  const bool lost = !this->room_.output_sent_on(this->aire_output_) || (this->aire_ir_held_ && !held);
  this->aire_ir_held_ = held;
  // Una orden IR prende el equipo: no sale si alguien lo tiene apagado a propósito. Con un manual prendido (modo y
  // consigna de la página Aire) manda el manual, salvo en una emergencia.
  if (!(act.set || act.send_on || cool || lost) || !in.can_send_on || (manual_on && !emergency)) return;
  // Sin orden nueva, la fija de la franja (la que pide la página Aire, también al soltar un manual; en emergencia no, ahí
  // vale el piso que ya tiene); si no hay, la que informa el equipo y, sin consigna conocida (un IRHVAC que nunca recibió
  // una orden), el objetivo o el tope.
  float temp = act.set ? act.value : emergency ? NAN : this->aire_.fixed(in.franja);
  if (!std::isfinite(temp) && in.have_setpoint) temp = in.setpoint_c;
  if (!std::isfinite(temp)) temp = in.target_c;
  if (!std::isfinite(temp)) temp = this->settings_.aire.max_c;
  Command command;
  command.output = this->aire_output_;
  command.kind = CommandKind::SWITCH;
  command.on = true;
  command.ir_mode = "cool";
  command.ir_temp_c = aire_setpoint_range(in.device_min_c, in.device_max_c, in.device_step_c).nearest(temp);
  command.cause = "consigna del aire";
  HttpRequest request;
  std::string reason;
  if (this->gateway_.build_command(command, request, &reason)) {
    this->outbox_.push_back(std::move(request));
    this->room_.note_sent_outside(command.output, true);
  } else if (act.set) {
    this->event_("aire-consigna", "error", reason, wall, now_ms);
  }
}

void Master::write_aire_(JsonObject out, uint32_t now_ms) const {
  const AireSetpointConfig &c = this->settings_.aire;
  const AireSetpointInput &in = this->aire_in_;
  out["enabled"] = c.enabled;
  out["mode"] = to_string(c.active_mode());
  out["idle"] = to_string(this->aire_.idle_reason());
  out["output"] = this->aire_output_;
  out["device"] = this->aire_device_;
  number_or_null(out, "setpoint", in.have_setpoint ? in.setpoint_c : NAN);
  number_or_null(out, "target", in.target_c);
  number_or_null(out, "temp", in.have_temp ? in.temp_c : NAN);
  number_or_null(out, "mean", this->aire_.window_mean(now_ms));
  out["franja"] = to_string(in.franja);
  out["why"] = to_string(this->aire_.why());
  out["text"] = this->aire_.last_text();
  out["emergency"] = this->aire_.emergency();
  out["alarm"] = this->aire_.alarm();
  out["door_open"] = in.door_open;
  number_or_null(out, "best_day", this->aire_.best(AireFranja::DAY));
  number_or_null(out, "best_night", this->aire_.best(AireFranja::NIGHT));
  number_or_null(out, "fixed", this->aire_.fixed(in.franja));
  out["min_c"] = c.min_c;
  out["max_c"] = c.max_c;
  out["next_step_s"] = this->aire_.next_step_ms(now_ms) / 1000U;
  JsonArray points = out["points"].to<JsonArray>();
  for (const auto &p : this->aire_points_()) points.add(p);
  std::string output;
  AireVia via = AireVia::NONE;
  if (const Device *device = this->aire_equipment_(output, false, &via)) {
    const float outlet = this->aire_outlet_(*device, now_ms);
    if (std::isfinite(outlet)) out["outlet_c"] = outlet;
    JsonObject equipment = out["equipment"].to<JsonObject>();
    equipment["device"] = device->id;
    equipment["via"] = to_string(via);
    if (via != AireVia::NODE) {
      // Por IR sin nodo Aire: no hay asistente ni protocolo que confirmar, y el estado es asumido (la última orden).
      // Un IRHVAC necesita la marca: sin ella no manda nada.
      equipment["assistant"] = false;
      const bool vendor = via == AireVia::IRHVAC && c.equipment.device == device->id && !c.equipment.protocol.empty();
      equipment["configured"] = via != AireVia::IRHVAC || vendor;
      if (vendor) equipment["vendor"] = c.equipment.protocol;
      equipment["assumed"] = true;
      const auto range = aire_range(this->gateway_, *device, this->registry_, output, via);
      equipment["min_c"] = range.min_c;
      equipment["max_c"] = range.max_c;
      equipment["step_c"] = range.step_c;
      return;
    }
    equipment["assistant"] = aire_search(this->gateway_, *device) != nullptr;
    const bool configured = aire_matches(this->gateway_, *device, c.equipment);
    equipment["configured"] = configured;
    if (configured) {
      equipment["protocol"] = c.equipment.protocol;
      equipment["type"] = c.equipment.type;
      if (c.equipment.tested_at > 0) equipment["tested_at"] = c.equipment.tested_at;
    }
  }
}

}  // namespace cp
