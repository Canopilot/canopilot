// Rutas de fases y ciclo de la API: phases (GET y POST), phases/activate, phases/schedule, cycle (POST),
// cycle/archive y los ciclos archivados (ciclo-N) que leen y escriben.
// api_ las prueba despues de api_equipos_; cada una compara metodo y path exactos.
#include <algorithm>
#include <string>
#include <vector>

#include "master.h"
#include "master_internal.h"
#include "config_json.h"
#include "phase.h"
#include "vpd.h"

namespace cp {

using namespace detail;

// Ciclos archivados: secciones ciclo-1, ciclo-2, ... del mismo almacén que la config. No se borran, así que el
// siguiente N es el primero que no existe.
static StoreRead read_archived_cycle(Store *store, int32_t n, std::string &data) {
  if (store == nullptr) return StoreRead::ABSENT;
  return store->read_status("ciclo-" + std::to_string(n), data);
}

bool Master::archive_cycle_(const std::vector<CycleEntry> &cycle, const std::string &close_on, const WallTime &wall) {
  // Sin pasadas no hay ciclo que archivar; sin almacén no hay dónde guardarlo (como save_).
  if (cycle.empty() || this->store_ == nullptr) return true;
  const std::string &open_on = cycle.front().started_on;
  int32_t open_day = 0, close_day = 0;
  const bool dated = parse_phase_date(open_on, open_day) && parse_phase_date(close_on, close_day);
  // Un ciclo de cero días (dos Ciclo nuevo el mismo día) no tiene nada que archivar.
  if (dated && close_day <= open_day) return true;
  int32_t n = 1;
  for (;; ++n) {
    std::string probe;
    const StoreRead status = read_archived_cycle(this->store_, n, probe);
    if (status == StoreRead::READ_FAILED) return false;
    if (status == StoreRead::ABSENT) break;
  }
  JsonDocument doc;
  doc["n"] = n;
  if (open_on.empty()) doc["inicio"] = nullptr;
  else doc["inicio"] = open_on;
  doc["fin"] = close_on;
  if (dated) doc["dias"] = close_day - open_day;
  else doc["dias"] = nullptr;
  JsonArray passes = doc["pasadas"].to<JsonArray>();
  for (size_t i = 0; i < cycle.size(); i++) {
    const auto &e = cycle[i];
    const std::string until = i + 1 < cycle.size() ? cycle[i + 1].started_on : close_on;
    JsonObject item = passes.add<JsonObject>();
    item["fase"] = e.phase;
    if (e.started_on.empty()) item["desde"] = nullptr;
    else item["desde"] = e.started_on;
    if (until.empty()) item["hasta"] = nullptr;
    else item["hasta"] = until;
    int32_t from = 0, to = 0;
    if (parse_phase_date(e.started_on, from) && parse_phase_date(until, to)) item["dias"] = to - from;
    else item["dias"] = nullptr;
  }
  // Notas del rango: eventos note del SD, día por día, de inicio (incluido) a cierre (excluido).
  JsonArray notes = doc["notas"].to<JsonArray>();
  if (dated && this->datalog_ != nullptr && wall.valid) {
    const int64_t offset_s = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day - wall.epoch_s;
    for (int32_t day = open_day; day < close_day; ++day)
      this->datalog_->read_day(day, [&](const std::string &line) {
        LogRecord r;
        if (!read_csv_record(line, offset_s, r) || r.kind != LogKind::EVENT || r.id != "note") return;
        JsonObject item = notes.add<JsonObject>();
        item["fecha"] = phase_date(day);
        item["texto"] = r.value;
        item["actor"] = r.cause;
      });
  }
  return this->store_->save("ciclo-" + std::to_string(n), to_json(doc));
}

ApiResponse Master::cycle_archive_(const std::string &query) {
  const auto n_text = query_param(query, "n");
  if (!n_text.empty()) {
    uint64_t n = 0;
    if (!unsigned_number(n_text, n, 1000000) || n == 0) return this->error_(400, "n inválido");
    std::string data;
    const StoreRead status = read_archived_cycle(this->store_, static_cast<int32_t>(n), data);
    if (status == StoreRead::READ_FAILED) return this->error_(503, "no se pudo leer el archivo de ciclos");
    if (status == StoreRead::ABSENT) return this->error_(404, "no existe ese ciclo");
    return ApiResponse{200, data};
  }
  JsonDocument out;
  JsonArray list = out["ciclos"].to<JsonArray>();
  for (int32_t n = 1;; ++n) {
    std::string data;
    const StoreRead status = read_archived_cycle(this->store_, n, data);
    if (status == StoreRead::ABSENT) break;
    if (status == StoreRead::READ_FAILED) return this->error_(503, "no se pudo leer el archivo de ciclos");
    JsonDocument doc;
    if (deserializeJson(doc, data) || !doc.is<JsonObjectConst>()) continue;
    JsonObject item = list.add<JsonObject>();
    item["n"] = n;
    item["inicio"] = doc["inicio"];
    item["fin"] = doc["fin"];
    item["dias"] = doc["dias"];
  }
  return ApiResponse{200, to_json(out)};
}

static void set_phase_mode(PhaseTable &table, bool advanced) {
  if (advanced && !table.advanced() && table.find("Flora tardía") == nullptr &&
      table.find("flora tardía") == nullptr) {
    const auto *flora = table.find("flora");
    Phase late = flora != nullptr ? *flora : default_phases()[1];
    late.name = "Flora tardía";
    late.started_on.clear();
    clear_phase_anchors(late);
    late.day.temp_c = 24.0f;  // PLACEHOLDER
    late.day_ramp.temp.final = late.day.temp_c;
    if (late.day.by == HumidityBy::VPD) {
      // Una Flora editada a más temperatura puede tener un VPD imposible a 24 °C.
      const float limit = saturation_vapor_pressure_kpa(late.day.temp_c);
      late.day.vpd_kpa = std::min(late.day.vpd_kpa, limit);
      if (late.day_ramp.humidity.final)
        late.day_ramp.humidity.final = std::min(*late.day_ramp.humidity.final, limit);
    }
    table.upsert(late);
    table.position_late_flora();
  }
  table.set_advanced(advanced);
}

ConfigurationResult detail::update_phases(JsonObjectConst req, Room &room, std::vector<ControllerConfig> &current_controllers,
    const std::vector<Rule> &rules, const WallTime &wall, uint32_t now_ms, ClimateConfigurationEffects &effects) {
  std::string error;
  const auto mode = req["advanced"];
  if (!mode.isUnbound() && !mode.is<bool>()) return ConfigurationResult{400, "advanced tiene que ser booleano"};
  if (!req["patch"].isUnbound() && !req["patch"].is<bool>())
    return ConfigurationResult{400, "patch tiene que ser booleano"};
  for (const char *key : {"automatic", "gradient"})
    if (!req[key].isUnbound() && !req[key].is<bool>())
      return ConfigurationResult{400, std::string(key) + " tiene que ser booleano"};
  const bool has_flags = mode.is<bool>() || req["automatic"].is<bool>() || req["gradient"].is<bool>();
  if (has_flags && req["phases"].isUnbound() && req["cycle"].isUnbound()) {
    auto table = room.phases();
    if (mode.is<bool>()) set_phase_mode(table, mode.as<bool>());
    if (req["automatic"].is<bool>()) table.set_automatic(req["automatic"].as<bool>());
    if (req["gradient"].is<bool>()) table.set_gradient(req["gradient"].as<bool>());
    room.set_phases(table, wall, now_ms);
    effects.persist_phases();
    return {};
  }
  const bool patch = req["patch"].is<bool>() && req["patch"].as<bool>();
  // La activa y la programada no vienen del cuerpo: sólo cambian por /activate y /schedule. Del pedido se leen la lista
  // y el historial; la activa sigue siendo la de ahora y tiene que estar en la lista (si no, 400, sin cambiar nada).
  // Con patch la lista es la tabla de ahora y cada fase trae sólo las claves que vinieron en el pedido.
  JsonDocument pedido;
  for (const char *key : {"automatic", "gradient"})
    if (!req[key].isUnbound()) pedido[key].set(req[key]);
  if (patch) {
    if (!req["phases"].is<JsonArrayConst>())
      return ConfigurationResult{400, "falta la lista de fases"};
    const JsonArrayConst parts = req["phases"].as<JsonArrayConst>();
    if (parts.size() == 0 && !has_flags) return {};
    std::vector<std::string> seen;
    for (JsonObjectConst part : parts) {
      if (!part["name"].is<const char *>())
        return ConfigurationResult{400, "fase sin nombre"};
      const std::string name = part["name"].as<const char *>();
      if (name.empty()) return ConfigurationResult{400, "fase sin nombre"};
      if (room.phases().find(name) == nullptr)
        return ConfigurationResult{404, "no existe esa fase"};
      if (std::find(seen.begin(), seen.end(), name) != seen.end())
        return ConfigurationResult{400, "fase repetida: " + name};
      seen.push_back(name);
    }
    JsonDocument base;
    write_phases(base.to<JsonObject>(), room.phases(), 0.0f, false);
    for (JsonObjectConst part : parts) {
      const std::string name = part["name"].as<const char *>();
      JsonObject row;
      for (JsonObject candidate : base["phases"].as<JsonArray>()) {
        if (candidate["name"].as<std::string>() == name) { row = candidate; break; }
      }
      const auto copy = [&](const char *key) {
        if (!part[key].isUnbound()) row[key].set(part[key]);
      };
      copy("lights_on");
      copy("light_minutes");
      copy("duration_days");
      copy("next");
      copy("light_pct");
      copy("started_on");
      if (!part["day"].isUnbound()) row["day"].set(part["day"]);
      if (!part["night"].isUnbound()) row["night"].set(part["night"]);
    }
    pedido["phases"].set(base["phases"]);
  } else {
    pedido["phases"].set(req["phases"]);
    if (!req["cycle"].isUnbound()) pedido["cycle"].set(req["cycle"]);
  }
  PhaseTable table = room.phases();
  if (!read_phases(pedido.as<JsonObjectConst>(), table, error, false))
    return ConfigurationResult{400, error};
  if (table.find(room.phases().active().name) == nullptr)
    return ConfigurationResult{400, "la fase activa no está en la lista"};
  // Quitar una fase que una regla usa: 409 con el nombre de la regla; ni la tabla ni los objetivos cambian.
  for (const auto &phase : room.phases().phases()) {
    if (table.find(phase.name) != nullptr) continue;
    const std::string uso = rule_using_phase(rules, phase.name);
    if (!uso.empty()) return ConfigurationResult{409, uso};
  }
  // Primero se podan los objetivos de fases borradas sobre una copia; el choque se evalúa contra
  // lo que quedaría guardado, y nada cambia si la tabla nueva se rechaza.
  auto controllers = current_controllers;
  bool targets_changed = false;
  for (auto &controller : controllers) {
    auto &targets = controller.targets;
    const auto old_size = targets.size();
    targets.erase(std::remove_if(targets.begin(), targets.end(), [&](const PhaseTarget &target) {
      return room.phases().find(target.phase) != nullptr && table.find(target.phase) == nullptr;
    }), targets.end());
    targets_changed = targets_changed || targets.size() != old_size;
  }
  const Phase &old_active = room.phases().active();
  Phase active = table.active();
  anchor_phase_edit(old_active, active, room.ramp_day(old_active, wall));
  table.upsert(active);
  if (mode.is<bool>()) set_phase_mode(table, mode.as<bool>());
  const std::string clash = controllers_clash(controllers, table.phases());
  if (!clash.empty())
    return ConfigurationResult{400, clash};
  // Sin dimmer, un nivel nuevo no se guarda: la web lo diría como si ya rigiera.
  if (room.config().dimmable_outputs.empty()) {
    for (const auto &phase : table.phases()) {
      const Phase *old = room.phases().find(phase.name);
      const int prev = old != nullptr ? old->light_pct : -1;
      if (phase.light_pct >= 1 && phase.light_pct != prev)
        return ConfigurationResult{400, "Sin efecto ahora; se aplicará cuando haya luces regulables"};
    }
  }
  if (targets_changed)
    current_controllers = std::move(controllers);
  room.set_phases(table, wall, now_ms);
  effects.persist_phases();
  if (targets_changed) {
    effects.persist_controllers();
    effects.apply();
  }
  return {};
}

ConfigurationResult detail::activate_phase(JsonObjectConst req, Room &room, const WallTime &wall, uint32_t now_ms,
    ClimateConfigurationEffects &effects) {
  const std::string name = req["name"].is<const char *>() ? req["name"].as<const char *>() : "";
  const Phase *old = room.phases().find(name);
  if (old == nullptr) return ConfigurationResult{404, "no existe esa fase"};
  Phase p = *old;
  clear_phase_anchors(p);
  if (!req["started_on"].isUnbound() && !req["started_on"].isNull()) {
    int32_t day = 0;
    if (!req["started_on"].is<const char *>() || !parse_phase_date(req["started_on"].as<std::string>(), day) ||
        (wall.valid && day > wall.day)) return ConfigurationResult{400, "fecha de inicio inválida o futura"};
    p.started_on = req["started_on"].as<std::string>();
  } else { p.started_on = wall.valid ? phase_date(wall.day) : ""; }
  // new_cycle reinicia el historial con esta sola pasada; sin fecha no hay pasada que registrar: se rechaza antes de mutar.
  const bool new_cycle = req["new_cycle"].is<bool>() && req["new_cycle"].as<bool>();
  if (new_cycle && p.started_on.empty()) return ConfigurationResult{409, "falta hora válida"};
  // Archivar antes de tocar nada: si no se guarda, el historial y la fase activa quedan como estaban.
  if (new_cycle && !effects.archive_cycle(room.phases().cycle(), p.started_on, wall))
    return ConfigurationResult{503, "no se pudo archivar el ciclo"};
  const std::string previous = room.phases().active().name;
  room.phases().upsert(p);
  // Activar otra fase conserva la transición programada; sólo se cancela si la activada es la programada.
  if (room.phases().scheduled_name() == name) room.phases().cancel_schedule();
  if (!room.set_phase(name, wall, now_ms))
    return ConfigurationResult{404, "no existe esa fase"};
  if (new_cycle) room.phases().replace_cycle({CycleEntry{name, p.started_on}});
  else record_pass(room.phases(), previous, p);
  effects.persist_phases();
  return {};
}

ConfigurationResult detail::schedule_phase(JsonObjectConst req, PhaseTable &phases, const WallTime &wall,
    ClimateConfigurationEffects &effects) {
  if (!req["scheduled"].isUnbound() && req["scheduled"].isNull()) {
    phases.cancel_schedule(); effects.persist_phases(); return {};
  }
  if (!wall.valid) return ConfigurationResult{409, "falta hora válida"};
  const std::string name = req["name"].is<const char *>() ? req["name"].as<std::string>() : "";
  const Phase *target = phases.find(name);
  if (target == nullptr) return ConfigurationResult{404, "no existe esa fase"};
  int32_t day = 0, minute = 0;
  const std::string on = req["on"].is<const char *>() ? req["on"].as<std::string>() : "";
  const std::string at = req["at"].is<const char *>() ? req["at"].as<std::string>() : "";
  if (!parse_phase_date(on, day)) return ConfigurationResult{400, "fecha programada inválida o no futura"};
  if (!at.empty() && !parse_phase_time(at, minute)) return ConfigurationResult{400, "hora programada inválida"};
  // Pasada la fecha, o el mismo día y ya pasado el minuto (sin hora: el encendido de la fase nueva), no se programa.
  if (day < wall.day || (day == wall.day && scheduled_minute(at, target->lights_on_minute) <= wall.sec_of_day / 60))
    return ConfigurationResult{400, "fecha y hora programadas ya pasaron"};
  phases.schedule(name, on, at); effects.persist_phases(); return {};
}

ConfigurationResult detail::update_cycle(JsonObjectConst req, PhaseTable &phases, const WallTime &wall, ClimateConfigurationEffects &effects) {
  // Fechas no futuras: contra hoy si hay reloj; sin reloj no hay hoy y no se valida el futuro (como phases/activate).
  const int32_t max_day = wall.valid ? wall.day : std::numeric_limits<int32_t>::max();
  Phase active = phases.active();
  if (req["end"].is<bool>() && req["end"].as<bool>()) {
    if (req["new"].is<bool>() && req["new"].as<bool>()) return ConfigurationResult{400, "end y new son excluyentes"};
    if (!wall.valid) return ConfigurationResult{409, "falta hora válida"};
    // El archivo es el mismo de Ciclo nuevo. No tocar nada hasta que quede guardado.
    if (!effects.archive_cycle(phases.cycle(), phase_date(wall.day), wall))
      return ConfigurationResult{503, "no se pudo archivar el ciclo"};
    active.started_on.clear();
    phases.upsert(active);
    phases.replace_cycle({});
    phases.set_automatic(false);
    phases.cancel_schedule();
    effects.persist_phases();
    return {};
  }
  if (req["new"].is<bool>() && req["new"].as<bool>()) {
    std::string on;
    if (!req["started_on"].isUnbound() && !req["started_on"].isNull()) {
      int32_t day = 0;
      if (!req["started_on"].is<const char *>() || !parse_phase_date(req["started_on"].as<std::string>(), day) ||
          day > max_day) return ConfigurationResult{400, "fecha de inicio inválida o futura"};
      on = req["started_on"].as<std::string>();
    } else {
      if (!wall.valid) return ConfigurationResult{409, "falta hora válida"};
      on = phase_date(wall.day);
    }
    // Archivar antes de reiniciar: si no se guarda, el historial y la fase activa quedan como estaban.
    if (!effects.archive_cycle(phases.cycle(), on, wall))
      return ConfigurationResult{503, "no se pudo archivar el ciclo"};
    active.started_on = on;
    clear_phase_anchors(active);
    phases.upsert(active);
    phases.replace_cycle({CycleEntry{active.name, on}});
    effects.persist_phases();
    return {};
  }
  if (!req["entries"].is<JsonArrayConst>()) return ConfigurationResult{400, "falta new, end o entries"};
  const JsonArrayConst entries = req["entries"].as<JsonArrayConst>();
  if (entries.size() < 1 || entries.size() > kMaxCycleEntries) return ConfigurationResult{400, "el ciclo tiene de 1 a 32 pasadas"};
  // Todo se valida antes de mutar: un 400 deja el historial y la fase activa como estaban.
  std::vector<CycleEntry> cycle;
  int32_t last_day = 0;
  for (JsonVariantConst e : entries) {
    const std::string phase = e["phase"].is<const char *>() ? e["phase"].as<std::string>() : "";
    if (phase.empty()) return ConfigurationResult{400, "pasada sin fase"};
    int32_t day = 0;
    if (!e["started_on"].is<const char *>() || !parse_phase_date(e["started_on"].as<std::string>(), day))
      return ConfigurationResult{400, "pasada con fecha inválida"};
    if (day > max_day) return ConfigurationResult{400, "pasada con fecha futura"};
    if (!cycle.empty() && day < last_day) return ConfigurationResult{400, "las fechas del ciclo no pueden decrecer"};
    last_day = day;
    cycle.push_back(CycleEntry{phase, e["started_on"].as<std::string>()});
  }
  if (cycle.back().phase != active.name) return ConfigurationResult{400, "la última pasada debe ser la fase activa"};
  if (active.started_on != cycle.back().started_on) clear_phase_anchors(active);
  active.started_on = cycle.back().started_on;
  phases.upsert(active);
  phases.replace_cycle(cycle);
  effects.persist_phases();
  return {};
}

void Master::ClimateConfigurationAdapter::persist_phases() { this->master_.api_save_(this->context_, "phases"); }
void Master::ClimateConfigurationAdapter::persist_controllers() { this->master_.api_save_(this->context_, "controllers"); }
void Master::ClimateConfigurationAdapter::apply() { this->master_.apply_room_config_(); }
bool Master::ClimateConfigurationAdapter::archive_cycle(const std::vector<CycleEntry> &cycle,
                                                        const std::string &close_on, const WallTime &wall) {
  return this->master_.archive_cycle_(cycle, close_on, wall);
}

std::optional<ApiResponse> Master::api_fases_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };
  // ---- fases ----
  // Plantilla portable: sólo recetas; nunca identidades, calibraciones ni fechas.
  if (get && path == "/cp/api/cycle/template") {
    JsonDocument doc;
    write_phases(doc.to<JsonObject>(), this->room_.phases(), 0.0f, false);
    for (const char *key : {"active", "scheduled", "cycle"}) doc.remove(key);
    for (JsonObject phase : doc["phases"].as<JsonArray>()) phase.remove("started_on");
    doc["formato"] = "canopilot-ciclo";
    doc["version"] = 1;
    JsonDocument controllers;
    write_controllers(controllers.to<JsonObject>(), this->controllers_);
    auto co2 = doc["co2"].to<JsonArray>();
    for (JsonObjectConst controller : controllers["controllers"].as<JsonArrayConst>())
      if (controller["variable"] == "co2") co2.add(controller["targets"]);
    JsonDocument programs;
    deserializeJson(programs, write_program_configuration(this->room_settings_.programs, {},
        this->room_settings_.programs_by_phase, this->room_settings_.phase_programs));
    auto irrigation = doc["irrigation"].to<JsonObject>();
    irrigation["programs_by_phase"] = programs["programs_by_phase"];
    irrigation["phase_programs"] = programs["phase_programs"];
    const JsonObject phase_programs = irrigation["phase_programs"].as<JsonObject>();
    for (JsonPair phase : phase_programs) {
      const JsonArray zones = phase.value()["zones"].as<JsonArray>();
      for (JsonObject zone : zones) {
        zone.remove("flow_ml_min"); zone.remove("prime_s");
      }
    }
    return ApiResponse{200, to_json(doc)};
  }
  if (post && (path == "/cp/api/cycle/template" || path == "/cp/api/cycle/template/validate")) {
    if (req["formato"] != "canopilot-ciclo" || !req["version"].is<int>() || req["version"].is<bool>() || req["version"] != 1)
      return this->error_(400, "formato o versión de ciclo desconocidos");
    for (const char *key : {"advanced", "automatic", "gradient"})
      if (!req[key].is<bool>()) return this->error_(400, std::string(key) + " tiene que ser booleano");
    JsonDocument plan;
    for (const char *key : {"phases", "advanced", "automatic", "gradient"}) plan[key].set(req[key]);
    if (!plan["phases"].is<JsonArray>() || plan["phases"].size() == 0)
      return this->error_(400, "falta la lista de fases");
    for (JsonVariant phase : plan["phases"].as<JsonArray>()) {
      if (!phase.is<JsonObject>()) return this->error_(400, "fase inválida");
      phase["started_on"] = nullptr;
      phase.as<JsonObject>().remove("ramp_anchor");
      // Evita heredar valores de los presets de fábrica.
      if (phase["light_pct"].isUnbound()) phase["light_pct"] = nullptr;
      if (phase["next"].isUnbound()) phase["next"] = nullptr;
    }
    plan["active"] = plan["phases"][0]["name"];
    plan["cycle"].to<JsonArray>(); plan["scheduled"] = nullptr;
    PhaseTable table;
    std::string error;
    if (!read_phases(plan.as<JsonObjectConst>(), table, error, true)) return this->error_(400, error);
    for (const auto &phase : this->room_.phases().phases())
      if (!table.find(phase.name)) {
        const auto usage = rule_using_phase(this->rules_, phase.name);
        if (!usage.empty()) return this->error_(409, usage);
      }
    auto settings = this->room_settings_;
    if (!req["irrigation"].isUnbound()) {
      const auto irrigation = req["irrigation"];
      if (!irrigation.is<JsonObjectConst>() || !irrigation["programs_by_phase"].is<bool>() ||
          !irrigation["phase_programs"].is<JsonObjectConst>()) return this->error_(400, "riego de ciclo inválido");
      JsonDocument clean;
      clean["programs_by_phase"] = irrigation["programs_by_phase"];
      clean["phase_programs"] = irrigation["phase_programs"];
      for (JsonPair phase : clean["phase_programs"].as<JsonObject>()) {
        if (!table.find(phase.key().c_str())) return this->error_(400, "riego para una fase inexistente");
        const JsonArray zones = phase.value()["zones"].as<JsonArray>();
        for (JsonObject zone : zones) {
          zone.remove("flow_ml_min"); zone.remove("prime_s");
        }
      }
      error = read_program_configuration(to_json(clean), settings.programs, settings.prime_s,
          settings.programs_by_phase, settings.phase_programs);
      if (!error.empty()) return this->error_(400, error);
    }
    auto controllers = this->controllers_;
    JsonDocument control;
    write_controllers(control.to<JsonObject>(), controllers);
    if (!req["co2"].is<JsonArrayConst>()) return this->error_(400, "falta la lista de objetivos CO₂");
    size_t index = 0;
    for (JsonObject controller : control["controllers"].as<JsonArray>()) {
      if (controller["variable"] == "co2") {
        if (index >= req["co2"].size()) return this->error_(400, "la cantidad de ambientes CO₂ debe coincidir");
        if (!req["co2"][index].is<JsonArrayConst>()) return this->error_(400, "objetivos CO₂ inválidos");
        controller["targets"] = req["co2"][index++];
      } else {
        auto targets = controller["targets"].as<JsonArray>();
        for (size_t i = targets.size(); i > 0; --i)
          if (!table.find(targets[i - 1]["phase"].as<std::string>())) targets.remove(i - 1);
      }
    }
    if (index != req["co2"].size()) return this->error_(400, "la cantidad de ambientes CO₂ debe coincidir");
    if (!read_controllers(control.as<JsonObjectConst>(), controllers, error)) return this->error_(400, error);
    for (const auto &controller : controllers)
      for (const auto &target : controller.targets)
        if (!table.find(target.phase)) return this->error_(400, "objetivo para una fase inexistente");
    error = controllers_clash(controllers, table.phases());
    if (!error.empty()) return this->error_(400, error);
    if (path == "/cp/api/cycle/template/validate") return ApiResponse{200, "{\"ok\":true}"};
    // Importar reemplaza el ciclo en curso: se archiva antes de tocar nada, como en Ciclo nuevo y Terminar ciclo.
    const auto &running = this->room_.phases().cycle();
    if (!running.empty()) {
      if (!wall.valid) return this->error_(409, "falta hora válida");
      if (!this->archive_cycle_(running, phase_date(wall.day), wall)) return this->error_(503, "no se pudo archivar el ciclo");
    }
    // El plan queda sin inicio ni salto programado: el usuario fecha el ciclo.
    this->controllers_ = std::move(controllers);
    this->room_settings_ = std::move(settings);
    this->room_.set_phases(table, wall, now_ms);
    this->api_save_(c, "phases"); this->api_save_(c, "controllers"); this->api_save_(c, "room");
    this->apply_room_config_();
    return ok();
  }
  if (get && path == "/cp/api/phases") {
    JsonDocument doc;
    const float offset = this->room_settings_.leaf_offset_c;
    write_phases(doc.to<JsonObject>(), this->room_.phases(), offset, false);
    const Phase &active = this->room_.phases().active();
    const auto today = doc["today"].to<JsonObject>();
    today["name"] = active.name;
    const int light_pct = this->room_.phases().light_pct(active, this->room_.ramp_day(active, wall));
    if (light_pct >= 1) today["light_pct"] = light_pct;
    else today["light_pct"] = nullptr;
    write_phase_targets(today, this->room_.phases().climate_phase(active, offset), this->room_.ramp_day(active, wall), offset);
    if (this->room_.config().dimmable_outputs.empty())
      doc["light_pct_notice"] = "Sin efecto ahora; se aplicará cuando haya luces regulables";
    else
      doc["light_pct_notice"] = nullptr;
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/phases") {
    ClimateConfigurationAdapter configuration(*this, c);
    const auto result = update_phases(req, this->room_, this->controllers_, this->rules_, wall, now_ms, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  // Renombrar: el nombre es la identidad de la fase, así que cambia de una vez en todo lo que la nombra (tabla, plan,
  // transición, ciclo en curso, objetivos, reglas y riego por fase). El historial guardado conserva el nombre viejo.
  if (post && path == "/cp/api/phases/rename") {
    const std::string from = req["from"].is<const char *>() ? req["from"].as<std::string>() : "";
    std::string to = req["to"].is<const char *>() ? req["to"].as<std::string>() : "";
    const auto blank = [](char ch) { return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r'; };
    while (!to.empty() && blank(to.back())) to.pop_back();
    while (!to.empty() && blank(to.front())) to.erase(0, 1);
    if (this->room_.phases().find(from) == nullptr) return this->error_(404, "no existe esa fase");
    if (to.empty()) return this->error_(400, "falta el nombre nuevo");
    if (to.size() > kPhaseNameMax) return this->error_(400, "el nombre puede tener hasta 64 caracteres");
    if (to == from) return ok();
    if (this->room_.phases().find(to) != nullptr) return this->error_(409, "ya hay una fase con ese nombre");
    auto controllers = this->controllers_;
    bool controllers_changed = false;
    for (auto &controller : controllers)
      for (auto &target : controller.targets)
        if (target.phase == from) { target.phase = to; controllers_changed = true; }
    auto rules = this->rules_;
    const bool rules_changed = rename_phase_in_rules(rules, from, to);
    auto settings = this->room_settings_;
    auto program = settings.phase_programs.extract(from);
    const bool programs_changed = !program.empty();
    if (programs_changed) {
      program.key() = to;
      settings.phase_programs.insert(std::move(program));
    }
    if (!this->room_.rename_phase(from, to)) return this->error_(400, "no se pudo renombrar la fase");
    this->controllers_ = std::move(controllers);
    this->rules_ = std::move(rules);
    this->room_settings_ = std::move(settings);
    this->api_save_(c, "phases");
    if (controllers_changed) this->api_save_(c, "controllers");
    if (rules_changed) this->api_save_(c, "rules");
    if (programs_changed) this->api_save_(c, "room");
    if (controllers_changed || rules_changed || programs_changed) this->apply_room_config_();
    return ok();
  }
  // Orden de la tabla: la web lo muestra así y la transición puntual ofrece las fases que siguen a la activa.
  if (post && path == "/cp/api/phases/order") {
    if (!req["names"].is<JsonArrayConst>()) return this->error_(400, "falta la lista de fases");
    std::vector<std::string> names;
    for (JsonVariantConst name : req["names"].as<JsonArrayConst>()) {
      if (!name.is<const char *>()) return this->error_(400, "cada fase va por su nombre");
      names.push_back(name.as<std::string>());
    }
    if (!this->room_.phases().reorder(names))
      return this->error_(409, "la lista no coincide con las fases guardadas");
    this->api_save_(c, "phases");
    return ok();
  }
  if (post && path == "/cp/api/phases/activate") {
    ClimateConfigurationAdapter configuration(*this, c);
    const auto result = activate_phase(req, this->room_, wall, now_ms, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  if (post && path == "/cp/api/phases/schedule") {
    ClimateConfigurationAdapter configuration(*this, c);
    const auto result = schedule_phase(req, this->room_.phases(), wall, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }

  if (post && path == "/cp/api/cycle") {
    ClimateConfigurationAdapter configuration(*this, c);
    const auto result = update_cycle(req, this->room_.phases(), wall, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }

  if (get && path == "/cp/api/cycle/archive") return this->cycle_archive_(query);
  return std::nullopt;
}

}  // namespace cp
