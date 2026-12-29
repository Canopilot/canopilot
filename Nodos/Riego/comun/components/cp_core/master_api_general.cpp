// Rutas generales de la API: estado, tareas, vistas, nota, alertas, topes y hora.
// api_ las prueba antes que a las demas areas; cada una compara metodo y path exactos.
#include "master.h"
#include "master_internal.h"
#include "clock.h"
#include "config_json.h"
#include "phase.h"

#include <algorithm>
#include <cmath>

namespace cp {

using namespace detail;

ConfigurationResult detail::update_tasks(JsonObjectConst req, std::vector<SavedTask> &current,
                                         TasksConfigurationEffects &effects) {
  std::string error;
  std::vector<SavedTask> tasks;
  if (!read_saved_tasks(req["tasks"], tasks, error)) return {400, error};
  for (auto &task : tasks) {
    const auto previous = std::find_if(current.begin(), current.end(), [&](const SavedTask &t) { return t.id == task.id; });
    if (previous == current.end() || !previous->review) continue;
    for (JsonObjectConst item : req["tasks"].as<JsonArrayConst>()) {
      if (item["id"].as<std::string>() != task.id) continue;
      if (!item["review"].is<bool>() || item["review"].as<bool>()) task.review = true;
      break;
    }
  }
  auto previous = current;
  current = std::move(tasks);
  if (!effects.persist_tasks()) {
    current = std::move(previous);
    return {503, "no se pudieron guardar las tareas"};
  }
  return {};
}

bool Master::TasksConfigurationAdapter::persist_tasks() { return this->master_.save_("tasks"); }

std::optional<ApiResponse> Master::api_general_(ApiCtx &c) {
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
  if (get && path == "/cp/api/state")
    return this->state_(wall, now_ms);
  if (get && path == "/cp/api/tasks") {
    JsonDocument doc;
    write_saved_tasks(doc["tasks"].to<JsonArray>(), this->tasks_);
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/tasks") {
    TasksConfigurationAdapter configuration(*this);
    const auto result = update_tasks(req, this->tasks_, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    JsonDocument doc;
    doc["ok"] = true;
    write_saved_tasks(doc["tasks"].to<JsonArray>(), this->tasks_);
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/tasks/run") {
    const JsonObjectConst expected = req["task"].as<JsonObjectConst>();
    const std::string id = expected["id"] | "";
    if (id.empty() || !expected["name"].is<const char *>() || !expected["path"].is<const char *>() ||
        !expected["body"].is<JsonObjectConst>())
      return this->error_(400, "task necesita id, name, path y body");
    const auto task = std::find_if(this->tasks_.begin(), this->tasks_.end(), [&](const SavedTask &saved) {
      return saved.id == id;
    });
    if (task == this->tasks_.end()) return this->error_(409, "la tarea ya no está", "task");
    if (task->review) return this->error_(409, "revisar la tarea antes de ejecutarla", "task");
    JsonDocument body;
    if (deserializeJson(body, task->body_json) || !body.is<JsonObjectConst>())
      return this->error_(500, "no se pudo leer el cuerpo guardado de la tarea");
    if (task->name != expected["name"].as<std::string>() || task->path != expected["path"].as<std::string>() ||
        !(body.as<JsonObjectConst>() == expected["body"].as<JsonObjectConst>()))
      return this->error_(409, "la tarea cambió", "task");

    const JsonVariantConst override_minutes = req["minutes"];
    const bool manual = task->path == "manual";
    if (manual) {
      const auto duration = override_minutes.isUnbound() ? body.as<JsonObjectConst>()["minutes"] : override_minutes;
      const double minutes = duration.as<double>();
      if (!duration.is<double>() || duration.is<bool>() || !std::isfinite(minutes) ||
          minutes < 1 || minutes > 10080 || std::floor(minutes) != minutes)
        return this->error_(400, "la duración de la tarea debe ser un entero entre 1 y 10080 minutos");
      body["minutes"] = minutes;
    } else if (!override_minutes.isUnbound()) {
      return this->error_(400, "minutes sólo se admite para tareas manuales");
    }
    // Comparación y admisión ocurren en la misma llamada al master.
    const std::string route = "/cp/api/" + task->path;
    ApiCtx run{false, true, route, c.query, wall, now_ms, body.as<JsonObjectConst>(), error, c.save_error};
    return manual ? this->api_manual_(run) : this->api_riego_(run);
  }
  if (get && path == "/cp/api/views") {
    JsonDocument doc;
    write_saved_views(doc["views"].to<JsonArray>(), this->views_);
    if (!this->pantalla_.empty()) doc["pantalla"] = serialized(this->pantalla_);
    if (!this->revision_.empty()) doc["revision"] = serialized(this->revision_);
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/views") {
    std::vector<std::string> views = this->views_;
    if (!req["views"].isUnbound() && !read_saved_views(req["views"], views, error)) return this->error_(400, error);
    std::string pantalla;
    if (!read_saved_screen(req["pantalla"], pantalla, error)) return this->error_(400, error);
    // Los clientes anteriores que sólo editan vistas conservan la pantalla elegida.
    if (req["pantalla"].isUnbound()) pantalla = this->pantalla_;
    // La revisión pendiente la pone el master (restaurar, mudar, reemplazar); la web sólo la cierra con null («Listo»).
    if (!req["revision"].isUnbound() && !req["revision"].isNull()) return this->error_(400, "revision sólo se puede cerrar (null)");
    const std::string revision = req["revision"].isUnbound() ? this->revision_ : "";
    JsonDocument doc;
    write_saved_views(doc["views"].to<JsonArray>(), views);
    if (!pantalla.empty()) doc["pantalla"] = serialized(pantalla);
    if (!revision.empty()) doc["revision"] = serialized(revision);
    // Fuera de la config: una vista es una preferencia de pantalla, no un cambio de la sala ni parte del respaldo.
    if ((!req["views"].isUnbound() || !req["pantalla"].isUnbound() || !req["revision"].isUnbound()) &&
        !this->store_views_(views, pantalla, revision))
      return this->error_(503, "no se pudieron guardar las vistas");
    this->views_ = std::move(views);
    this->pantalla_ = std::move(pantalla);
    this->revision_ = revision;
    doc["ok"] = true;
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/note") {
    if (!req["text"].is<const char *>()) return this->error_(400, "text debe ser texto");
    const std::string text = req["text"].as<std::string>();
    if (text.empty() || text.find_first_not_of(" \t\r\n") == std::string::npos || text.size() > 512)
      return this->error_(400, "text debe tener contenido y hasta 512 bytes");
    if (this->datalog_ == nullptr || !this->datalog_->ready()) return this->error_(503, "almacenamiento no disponible");
    const std::string actor = req["actor"] | "web";
    this->event_("note", text, actor, wall, now_ms);
    if (!this->datalog_->saved()) return this->error_(503, "no se pudo guardar la nota");
    // La vista corta: con la fase y los días de ese momento, que después cambian.
    SavedNote n;
    n.text = text; n.actor = actor;
    const auto &active = this->room_.phases().active();
    n.phase = active.name;
    const auto &cycle = this->room_.phases().cycle();
    int32_t start = 0;
    if (wall.valid) {
      n.epoch = wall.epoch_s;
      if (parse_phase_date(active.started_on, start) && wall.day >= start) n.phase_day = wall.day - start + 1;
      if (!cycle.empty() && parse_phase_date(cycle.front().started_on, start) && wall.day >= start)
        n.cycle_day = wall.day - start + 1;
    }
    this->notes_.push_back(std::move(n));
    while (this->notes_.size() > kNotesKept) this->notes_.pop_front();
    // Si el almacén falla, la nota igual quedó en el CSV: no se informa como no guardada.
    if (this->store_ != nullptr) this->store_->save("notas", this->notes_json_(false));
    return ok();
  }
  if (get && path == "/cp/api/notes") return ApiResponse{200, this->notes_json_(true)};
  if (get && path == "/cp/api/alerts") {
    JsonDocument doc;
    // ?history=0: sin el historial (hasta 128 eventos). Ajustes sólo lee watch, notify y controls.
    bool history_asked = false;
    const bool with_history = query_param(query, "history", &history_asked) != "0";
    auto active = doc["active"].to<JsonArray>();
    const auto write = [](JsonObject o, const Alerts::Event &a) {
      o["key"] = a.key; o["text"] = a.text; o["active"] = a.active;
      if (a.epoch_s != 0) o["epoch"] = a.epoch_s; else o["epoch"] = nullptr;
      if (a.ref.empty()) return;
      auto ref = o["ref"].to<JsonArray>();
      for (size_t i = 0; i <= a.ref.size();) {
        const size_t cut = a.ref.find('\n', i);
        const size_t n = cut == std::string::npos ? a.ref.size() : cut;
        if (n > i) ref.add(a.ref.substr(i, n - i));
        if (cut == std::string::npos) break;
        i = n + 1;
      }
    };
    for (const auto &a : this->room_.alerts().active()) {
      auto o = active.add<JsonObject>(); write(o, a.second);
      o["age_s"] = ms_since(a.second.at_ms, now_ms) / 1000U;
      // occurrence es esta vez del aviso: el descarte la devuelve y sólo vale mientras siga siendo la vigente.
      o["occurrence"] = a.second.at_ms;
      if (a.second.device.empty()) o["device"] = nullptr; else o["device"] = a.second.device;
      o["dismissed"] = this->room_.alerts().is_dismissed(a.first);
      // Si salió por Telegram: llegó (con la hora) o no. Mientras espera su respuesta no se dice nada.
      if (const auto *sent = this->delivery_.delivered(a.first, a.second.at_ms); sent != nullptr && (sent->ok || sent->failed)) {
        auto delivery = o["delivery"].to<JsonObject>();
        delivery["ok"] = sent->ok;
        if (sent->ok && wall.valid) delivery["epoch"] = wall.epoch_s - static_cast<int64_t>(ms_since(sent->ok_ms, now_ms) / 1000U);
      }
    }
    if (with_history) {
      auto history = doc["history"].to<JsonArray>();
      const auto &events = this->room_.alerts().history();
      for (auto it = events.rbegin(); it != events.rend(); ++it) write(history.add<JsonObject>(), *it);
    }
    doc["capacity"] = 128;
    // watch: qué vigila cada aviso ahora; notify: adónde salen. Los dice el master para que la web no los deduzca.
    // Están todos los avisos que evalúa: los de la sala (Room::alert_watch), el equipo sin señal y las fallas de riego,
    // aire y órdenes (failures, sin ajuste: siempre on).
    auto watch = doc["watch"].to<JsonArray>();
    for (const auto &w : this->room_.alert_watch(wall, now_ms)) {
      auto o = watch.add<JsonObject>();
      o["id"] = w.id;
      o["state"] = w.state;
      if (w.reason != nullptr) o["reason"] = w.reason;
    }
    bool confirmed = false;
    for (const auto &d : this->registry_.devices()) confirmed = confirmed || d.status == DeviceStatus::CONFIRMED;
    if (confirmed) {
      auto o = watch.add<JsonObject>();
      o["id"] = "device_silent";
      o["state"] = "on";
      auto down = watch.add<JsonObject>();
      down["id"] = "room_down";
      down["state"] = this->settings_.room_down_min == 0 ? "off" : "on";
    }
    auto failures = watch.add<JsonObject>();
    failures["id"] = "failures";
    failures["state"] = "on";
    auto notify = doc["notify"].to<JsonObject>();
    notify["telegram"] = telegram_configured(this->settings_);
    const auto *last = this->delivery_.last();
    notify["failed"] = last != nullptr && !last->ok;
    // local_only: los controles listados cuyas acciones quedan sólo en el registro, sin Telegram (el corte por puerta).
    auto local_only = notify["local_only"].to<JsonArray>();
    // controls: los controles que intervienen (guardia de CO2, corte por puerta), si están armados, sobre qué salidas
    // actúan y su última acción desde el arranque (null si no hubo).
    auto controls = doc["controls"].to<JsonArray>();
    for (const auto &c : this->room_.interventions(now_ms)) {
      auto o = controls.add<JsonObject>();
      o["id"] = c.id;
      if (std::string(c.id) == "door_cut") local_only.add(c.id);
      o["armed"] = c.armed;
      auto outs = o["outputs"].to<JsonArray>();
      for (const auto &key : c.outputs) outs.add(key);
      if (!c.has_last) {
        o["last"] = nullptr;
        continue;
      }
      auto l = o["last"].to<JsonObject>();
      l["action"] = c.last_blocked ? "block" : "release";
      l["cause"] = c.last_cause;
      l["age_s"] = ms_since(c.last_ms, now_ms) / 1000U;
    }
    return ApiResponse{200, to_json(doc)};
  }
  if (get && path == "/cp/api/limits") {
    // Topes que la web aplica: los carga al arrancar en vez de tenerlos copiados.
    JsonDocument doc;
    auto temp = doc["temp_c"].to<JsonObject>();
    temp["min"] = kTempMinC;
    temp["max"] = kTempMaxC;
    auto atajo = doc["atajo_minutos"].to<JsonObject>();
    atajo["min"] = kAtajoMinMinutos;
    atajo["max"] = kAtajoMaxMinutos;
    doc["prueba_riego_max_s"] = kPruebaRiegoMaxS;
    doc["prueba_bomba_max_s"] = kPruebaBombaMaxS;
    doc["pulso_co2_max_s"] = kPulsoCo2MaxS;
    doc["vistas_max"] = kMaxViews;
    doc["senales_max"] = kMaxSenalesGrafico;
    doc["telegram_espera_s"] = kTelegramEsperaMs / 1000U;
    // Qué le hace cada rol a cada variable de un ambiente: la web ofrece sólo los roles que la mueven y pregunta el
    // sentido sólo donde dice "elegir".
    auto efectos = doc["efectos"].to<JsonObject>();
    for (const Variable variable : {Variable::TEMP, Variable::RH, Variable::VPD, Variable::CO2}) {
      auto porRol = efectos[to_string(variable)].to<JsonObject>();
      for (const std::string &role : controller_roles()) {
        const RoleEffect effect = role_effect(role, variable);
        if (effect != RoleEffect::NONE)
          porRol[role] = effect == RoleEffect::LOWERS ? "lowers" : effect == RoleEffect::RAISES ? "raises" : "elegir";
      }
    }
    doc["fase_nombre_max"] = kPhaseNameMax;
    auto fase = doc["fase_nueva"].to<JsonObject>();
    fase["light_minutes"] = kFaseNuevaLightMinutes;
    fase["lights_on_minute"] = kDefaultLightsOnMinute;
    auto dia = fase["day"].to<JsonObject>();
    dia["temp_c"] = kFaseNuevaDiaTempC;
    dia["rh_pct"] = kFaseNuevaRh;
    auto noche = fase["night"].to<JsonObject>();
    noche["temp_c"] = kFaseNuevaNocheTempC;
    noche["rh_pct"] = kFaseNuevaRh;
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/time") {
    if (!req["epoch"].is<double>())
      return this->error_(400, "falta epoch");
    const double epoch = req["epoch"].as<double>();
    // Sólo se usa si el master no tiene hora: SNTP de internet manda sobre el celular.
    if (!wall.valid && this->clock_setter_ != nullptr && epoch > 1.6e9 && epoch < 4.0e9)
      this->clock_setter_->set_epoch(static_cast<int64_t>(epoch));
    return ok();
  }
  if (post && path == "/cp/api/alerts/dismiss") {
    // Valida todos los items antes de descartar ninguno: un item malo da 400 y no toca la lista.
    if (!req["items"].is<JsonArrayConst>()) return this->error_(400, "items debe ser una lista");
    const JsonArrayConst items = req["items"].as<JsonArrayConst>();
    for (JsonVariantConst item : items) {
      const JsonObjectConst o = item.as<JsonObjectConst>();
      if (o.isNull() || !o["key"].is<const char *>() || !o["occurrence"].is<uint32_t>())
        return this->error_(400, "cada item necesita key (texto) y occurrence (número)");
    }
    uint32_t dismissed = 0;
    for (JsonVariantConst item : items) {
      const JsonObjectConst o = item.as<JsonObjectConst>();
      if (this->room_.alerts().dismiss(o["key"].as<std::string>(), o["occurrence"].as<uint32_t>())) dismissed++;
    }
    JsonDocument doc;
    doc["dismissed"] = dismissed;
    return ApiResponse{200, to_json(doc)};
  }
  return std::nullopt;
}

}  // namespace cp
