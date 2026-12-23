// Rutas de riego de la API: irrigate, irrigation/zones, irrigation/programs (GET y POST), irrigation/pump, irrigation/settings,
// irrigate/stop, irrigation/test, irrigation/test/stop, irrigate/pause e irrigate/resume.
// api_ las prueba despues de api_manual_; cada una compara metodo y path exactos.
#include "master.h"
#include "master_internal.h"

#include <cmath>
#include <cstdio>

namespace cp {

using namespace detail;

namespace {

// «Regué» admite una hora de hasta 48 h atrás.
constexpr int kHandWateredMaxAgoMin = 2880;

// El ajuste pertenece al equipo de la válvula efectiva, no al de la bomba.
std::string zone_limit_error(const IrrigationConfig &config, const DeviceRegistry &registry, const DeviceGateway &gateway,
                             int zone, uint32_t duration_ms, bool include_prime) {
  const size_t index = static_cast<size_t>(zone - 1);
  if (index >= config.zone_valves.size()) return {};
  const Device *device = nullptr;
  const EntityLink *link = nullptr;
  if (!registry.link_for_key(config.zone_valves[index], device, link)) return {};
  const float max_seconds = gateway.zone_open_max_seconds(device->id);
  if (!std::isfinite(max_seconds)) return {};
  if (max_seconds == 0.0f) return "Máximo de la zona en 0 s: la válvula no abre";
  const uint32_t prime = include_prime && index < config.prime_s.size() ? config.prime_s[index] : 0U;
  if (duration_ms + static_cast<uint64_t>(prime) * 1000U <= static_cast<double>(max_seconds) * 1000.0) return {};
  return std::string(include_prime ? "El riego con cebado supera el máximo de la zona (" : "La prueba supera el máximo de la zona (") +
      std::to_string(static_cast<uint32_t>(max_seconds)) + " s)";
}

}  // namespace

// Preparación por zona, para que Hoy, Programas e Instalación digan lo mismo. pump: la salida de la bomba (null = sin
// bomba o con presostato, ver pressure_switch). Por zona con válvula o con programa (el efectivo: el de la fase activa si
// hay programas por fase): valve y device (la salida y su equipo; device null si el enlace ya no existe), max_s (Zona max
// abierta que informó el equipo; null = sin dato), flow_ml_min (caudal medido; 0 = sin medir) y missing, lo que le falta
// para regar: valve (sin válvula o con un enlace que ya no existe), device_silent (el equipo no contesta), max_unknown o
// max_zero. ready = missing vacío.
std::string Master::irrigation_zones_json_(uint32_t now_ms) const {
  JsonDocument doc;
  const auto &config = this->room_.irrigation().config();
  doc["pressure_switch"] = config.pressure_switch;
  if (config.pump.empty() || config.pressure_switch) doc["pump"] = nullptr;
  else doc["pump"] = config.pump;
  auto zones = doc["zones"].to<JsonArray>();
  const auto &valves = config.zone_valves;
  const auto &programs = this->room_.effective_programs();
  const auto &general = this->room_settings_.programs;
  for (size_t i = 0; i < static_cast<size_t>(kProgramZones); ++i) {
    const std::string valve = i < valves.size() ? valves[i] : std::string();
    const bool program = i < programs.size() && (programs[i].enabled || programs[i].programmed);
    if (valve.empty() && !program) continue;
    JsonObject z = zones.add<JsonObject>();
    z["zone"] = static_cast<int>(i + 1);
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    const bool linked = !valve.empty() && this->registry_.link_for_key(valve, device, link);
    const float max_s = linked ? this->gateway_.zone_open_max_seconds(device->id) : NAN;
    if (valve.empty()) z["valve"] = nullptr; else z["valve"] = valve;
    if (linked) z["device"] = device->id; else z["device"] = nullptr;
    if (std::isfinite(max_s)) z["max_s"] = max_s; else z["max_s"] = nullptr;
    z["flow_ml_min"] = i < general.size() ? general[i].flow_ml_min : 0.0f;
    auto missing = z["missing"].to<JsonArray>();
    if (!linked) {
      missing.add("valve");
    } else {
      if (std::string(this->device_contact_(*device, now_ms)) != "responding") missing.add("device_silent");
      if (!std::isfinite(max_s)) missing.add("max_unknown");
      else if (max_s == 0.0f) missing.add("max_zero");
    }
    z["ready"] = missing.size() == 0;
  }
  return to_json(doc);
}

std::optional<ApiResponse> Master::api_riego_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] std::string &error = c.error;
  [[maybe_unused]] const auto save = [this, &c](const std::string &section) { this->api_save_(c, section); };
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };
  if (post && path == "/cp/api/irrigate") {
    if (this->room_.irrigation_paused()) return this->error_(409, "riego pausado por atajo");
    // Cuerpo: {zone, seconds} o {zone, ml}. ml se pasa a segundos con el caudal calibrado de la zona.
    const bool repeat = req["zone"].isUnbound() && req["seconds"].isUnbound() && req["ml"].isUnbound();
    if (repeat && this->last_irrigation_zone_ == 0) return this->error_(409, "no hay último riego manual");
    const bool has_seconds = !req["seconds"].isUnbound();
    const bool has_ml = !req["ml"].isUnbound();
    if (!repeat && (req["zone"].is<bool>() || has_seconds == has_ml)) return this->error_(400, "zona inexistente o sin duración");
    const int zone = repeat ? this->last_irrigation_zone_ : (req["zone"].is<int>() ? req["zone"].as<int>() : 0);
    if (zone < 1 || zone > kProgramZones) return this->error_(400, "zona inexistente o sin duración");
    float seconds = repeat ? this->last_irrigation_seconds_ : 0.0f;
    if (has_seconds && !(req["seconds"].is<float>() && !req["seconds"].is<bool>())) return this->error_(400, "segundos inválidos");
    if (has_ml && !(req["ml"].is<float>() && !req["ml"].is<bool>())) return this->error_(400, "ml inválidos");
    if (has_seconds) seconds = req["seconds"].as<float>();
    if (has_ml) {
      const float flow = this->room_settings_.programs[static_cast<size_t>(zone - 1)].flow_ml_min;
      if (!(flow > 0.0f)) return this->error_(409, "zona sin caudal");
      seconds = req["ml"].as<float>() / flow * 60.0f;
    }
    if (!std::isfinite(seconds) || seconds <= 0.0f || seconds > 604800.0f) return this->error_(400, "zona inexistente o sin duración");
    if (this->room_.irrigation_test().active) return this->error_(409, "hay una prueba en curso");
    // Manual con riego en curso (o con uno ya en cola): no se encola detrás; se rechaza.
    const auto &riego = this->room_.irrigation();
    if (riego.running() || riego.queued() > 0) return this->error_(409, "ya hay un riego en curso");
    const uint32_t duration_ms = static_cast<uint32_t>(std::lround(seconds * 1000.0f));
    const std::string limit_error = zone_limit_error(riego.config(), this->registry_, this->gateway_, zone, duration_ms, true);
    if (!limit_error.empty()) return this->error_(409, limit_error);
    const bool accepted = this->room_.irrigate_manual(zone, duration_ms);
    if (!accepted)
      return this->error_(400, "zona inexistente o sin duración");
    this->last_irrigation_zone_ = zone; this->last_irrigation_seconds_ = seconds;
    return ok();
  }
  // «Regué»: anota un riego hecho a mano (manguera, regadera). Sólo registro: no abre válvulas, no toca programas ni cola.
  // Cuerpo: {liters?, ago_min?, actor?}. ago_min = minutos atrás (0 a 48 h); el evento lleva la hora de entonces.
  if (post && path == "/cp/api/irrigation/hand") {
    const JsonVariantConst liters = req["liters"], ago = req["ago_min"];
    if (!liters.isNull() && !(liters.is<float>() && !liters.is<bool>() && liters.as<float>() > 0.0f && liters.as<float>() <= 10000.0f))
      return this->error_(400, "liters debe ser mayor que 0 y hasta 10000");
    if (!ago.isNull() && !(ago.is<int>() && !ago.is<bool>() && ago.as<int>() >= 0 && ago.as<int>() <= kHandWateredMaxAgoMin))
      return this->error_(400, "ago_min debe ser un entero de 0 a 2880 (48 h)");
    if (!wall.valid) return this->error_(409, "sin hora del master: no se puede anotar el riego");
    if (this->datalog_ == nullptr || !this->datalog_->ready()) return this->error_(503, "almacenamiento no disponible");
    // La hora local retrocede lo mismo que la UTC: el desfase de zona de ese día no cambia.
    const int64_t back = static_cast<int64_t>(ago.isNull() ? 0 : ago.as<int>()) * 60;
    const int64_t local = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day - back;
    WallTime when = wall;
    when.epoch_s = wall.epoch_s - back;
    when.day = static_cast<int32_t>(local >= 0 ? local / kSecondsPerDay : -((-local + kSecondsPerDay - 1) / kSecondsPerDay));
    when.sec_of_day = static_cast<int32_t>(local - static_cast<int64_t>(when.day) * kSecondsPerDay);
    std::string value = "a mano";
    if (!liters.isNull()) {
      char buf[24];
      snprintf(buf, sizeof(buf), " %.6g L", static_cast<double>(liters.as<float>()));
      value += buf;
    }
    this->event_("riego", value, req["actor"] | "web", when, now_ms);
    if (!this->datalog_->saved()) return this->error_(503, "no se pudo guardar el riego");
    return ok();
  }
  if (get && path == "/cp/api/irrigation/zones") return ApiResponse{200, this->irrigation_zones_json_(now_ms)};
  if (get && path == "/cp/api/irrigation/programs") {
    return ApiResponse{200, write_program_configuration(this->room_settings_.programs, this->room_settings_.prime_s,
                                                       this->room_settings_.programs_by_phase,
                                                       this->room_settings_.phase_programs)};
  }
  if (post && path == "/cp/api/irrigation/programs") {
    std::string raw;
    serializeJson(req, raw);
    RoomSettings settings = this->room_settings_;
    const std::string program_error = read_program_configuration(raw, settings.programs, settings.prime_s,
                                                                 settings.programs_by_phase, settings.phase_programs);
    if (!program_error.empty()) return this->error_(400, program_error);
    // «Programada» tiene una sola regla: la zona queda programada cuando se guarda desde Programas (programmed: true) y
    // no se desprograma. Sin el campo, o en false, conserva lo guardado; acá no se deduce de los valores. Una zona que el
    // pedido no trae vuelve a fábrica, sin programa.
    const auto marcar = [](std::vector<ZoneProgram> &next, const std::vector<ZoneProgram> &before, JsonArrayConst zones) {
      for (JsonObjectConst zone : zones) {
        const int n = zone["zone"] | 0;
        if (n < 1 || static_cast<size_t>(n) > next.size()) continue;
        const size_t i = static_cast<size_t>(n - 1);
        next[i].programmed = zone["programmed"] == true || (i < before.size() && before[i].programmed);
      }
    };
    if (!req["zones"].isUnbound()) marcar(settings.programs, this->room_settings_.programs, req["zones"].as<JsonArrayConst>());
    if (!req["phase_programs"].isUnbound())
      for (auto &entry : settings.phase_programs) {
        const auto before = this->room_settings_.phase_programs.find(entry.first);
        marcar(entry.second, before == this->room_settings_.phase_programs.end() ? std::vector<ZoneProgram>() : before->second,
               req["phase_programs"][entry.first]["zones"].as<JsonArrayConst>());
      }
    this->room_settings_ = std::move(settings);
    save("room");
    this->apply_room_config_();
    return ok();
  }
  if (post && path == "/cp/api/irrigation/pump") {
    if (!req["pressure_switch"].is<bool>()) return this->error_(400, "presostato: tiene que ser verdadero o falso");
    this->room_settings_.pressure_switch = req["pressure_switch"].as<bool>();
    save("room");
    this->apply_room_config_();
    return ok();
  }
  if (post && path == "/cp/api/irrigation/settings") {
    // Parcial: los campos que no vienen quedan como estaban; fuera de rango, 400 y nada cambia.
    RoomSettings s = this->room_settings_;
    if (!read_irrigation_settings(req, s, error)) return this->error_(400, error);
    this->room_settings_ = s;
    save("room");
    this->apply_room_config_();
    return ok();
  }
  if (post && path == "/cp/api/irrigate/stop") {
    this->room_.stop_irrigation();
    return ok();
  }
  // Prueba de riego: {zone:N, seconds} (válvula sola, 1-300 s) o {pump:true, seconds} (bomba sola, 1-10 s).
  if (post && path == "/cp/api/irrigation/test") {
    if (this->room_.irrigation_paused()) return this->error_(409, "riego pausado por atajo");
    const bool pump_test = req["pump"].is<bool>() && req["pump"].as<bool>();
    const int zone = req["zone"].is<int>() ? req["zone"].as<int>() : 0;
    if (!pump_test && (zone < 1 || zone > kProgramZones)) return this->error_(400, "zona inexistente");
    const bool seconds_ok = req["seconds"].is<float>() && !req["seconds"].is<bool>();
    const float seconds = seconds_ok ? req["seconds"].as<float>() : 0.0f;
    const float max_seconds = pump_test ? kPruebaBombaMaxS : kPruebaRiegoMaxS;
    if (!seconds_ok || !(seconds >= 1.0f && seconds <= max_seconds)) return this->error_(400, "segundos fuera de rango");
    if (pump_test && this->room_settings_.pressure_switch) return this->error_(409, "con presostato la bomba queda prendida");
    const auto &riego = this->room_.irrigation();
    if (riego.running() || riego.queued() > 0 || this->room_.irrigation_test().active)
      return this->error_(409, "ya hay un riego en curso");
    const uint32_t duration_ms = static_cast<uint32_t>(std::lround(seconds * 1000.0f));
    if (!pump_test) {
      const std::string limit_error = zone_limit_error(riego.config(), this->registry_, this->gateway_, zone, duration_ms, false);
      if (!limit_error.empty()) return this->error_(409, limit_error);
    }
    if (!this->room_.start_irrigation_test(pump_test ? 0 : zone, pump_test, duration_ms, now_ms))
      return this->error_(400, pump_test ? "sin bomba configurada" : "zona inexistente");
    return ok();
  }
  if (post && path == "/cp/api/irrigation/test/stop") {
    this->room_.stop_irrigation_test();
    return ok();
  }
  if (post && path == "/cp/api/irrigate/pause") {
    if (!this->room_.pause_irrigation(now_ms))
      return this->error_(409, "no hay un riego activo que se pueda pausar");
    return ApiResponse{202, R"({"ok":true,"stage":"pause_requested"})"};
  }
  if (post && path == "/cp/api/irrigate/resume") {
    if (!this->room_.resume_irrigation())
      return this->error_(409, "el riego no está pausado");
    return ApiResponse{202, R"({"ok":true,"stage":"resume_requested"})"};
  }
  return std::nullopt;
}

}  // namespace cp
