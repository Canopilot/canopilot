// Rutas de control de la API: controllers (GET y POST), rules (GET y POST) y rules/enable.
// api_ las prueba despues de api_fases_; cada una compara metodo y path exactos.
#include <algorithm>
#include <string>
#include <vector>

#include "master.h"
#include "master_internal.h"
#include "config_json.h"
#include "phase.h"

namespace cp {

using namespace detail;

namespace {
constexpr int64_t kBandCountsShiftS = 12 * 3600;
constexpr int64_t kBandCountsMaxAgeS = 36 * 3600;
void put_count(JsonArray out, const DayCount &c) { out.add(c.in); out.add(c.total); }
bool get_count(JsonVariantConst in, DayCount &c) {
  if (!in.is<JsonArrayConst>() || in.size() != 2 || !in[0].is<uint32_t>() || !in[1].is<uint32_t>()) return false;
  c.in = in[0].as<uint32_t>();
  c.total = in[1].as<uint32_t>();
  return c.in <= c.total;
}
}  // namespace

std::string band_counts_to_json(const std::vector<Controller> &controllers, int64_t saved_at) {
  JsonDocument doc;
  doc["v"] = 1;
  doc["saved_at"] = saved_at;
  auto items = doc["items"].to<JsonArray>();
  for (const Controller &c : controllers) {
    const DayCounts &t = c.today();
    auto item = items.add<JsonObject>();
    item["id"] = c.config().id;
    item["slot"] = c.counted_slot();
    put_count(item["day"].to<JsonArray>(), t.day);
    put_count(item["night"].to<JsonArray>(), t.night);
    put_count(item["last_day"].to<JsonArray>(), t.last_day);
    put_count(item["last_night"].to<JsonArray>(), t.last_night);
  }
  return doc.overflowed() ? std::string() : to_json(doc);
}

void band_counts_restore(std::vector<Controller> &controllers, const std::string &raw, int64_t now_epoch) {
  JsonDocument doc;
  if (raw.empty() || deserializeJson(doc, raw) || doc["v"] != 1 || !doc["saved_at"].is<int64_t>() ||
      !doc["items"].is<JsonArrayConst>())
    return;
  const int64_t age = now_epoch - doc["saved_at"].as<int64_t>();
  if (age < 0 || age > kBandCountsMaxAgeS) return;
  for (JsonObjectConst item : doc["items"].as<JsonArrayConst>()) {
    const std::string id = item["id"] | "";
    const int8_t slot = item["slot"] | static_cast<int8_t>(-1);
    DayCounts t;
    if (id.empty() || slot < -1 || slot > 1 || !get_count(item["day"], t.day) || !get_count(item["night"], t.night) ||
        !get_count(item["last_day"], t.last_day) || !get_count(item["last_night"], t.last_night))
      continue;
    for (Controller &c : controllers) {
      if (c.config().id != id) continue;
      if (age < kBandCountsShiftS) {
        c.restore_counts(t, slot);
      } else {
        // Las dos franjas ya volvieron a empezar: lo contado es la anterior. Sin franja contada, el primer minuto
        // nuevo no corre nada a last_*.
        if (t.day.total > 0) t.last_day = t.day;
        if (t.night.total > 0) t.last_night = t.night;
        t.day = DayCount{};
        t.night = DayCount{};
        c.restore_counts(t, -1);
      }
      break;
    }
  }
}

ConfigurationResult detail::update_controllers(JsonObjectConst req, std::vector<ControllerConfig> &controllers,
    const PhaseTable &phases, const std::vector<Rule> &rules, bool co2_sensor_linked,
    const ConfigurationCatalog &catalog, ClimateConfigurationEffects &effects) {
  if (!req["patch"].isUnbound() && !req["patch"].is<bool>())
    return ConfigurationResult{400, "patch tiene que ser booleano"};
  const bool patch = req["patch"].is<bool>() && req["patch"].as<bool>();
  std::string error;
  std::vector<ControllerConfig> list;
  if (patch) {
    // Sólo se reemplazan los objetivos de los id nombrados. El pulso, la espera, la banda, las salidas
    // y el resto de los ambientes quedan como están: la válvula no cambia de conducta.
    if (!req["controllers"].is<JsonArrayConst>())
      return ConfigurationResult{400, "falta la lista de controladores"};
    const JsonArrayConst parts = req["controllers"].as<JsonArrayConst>();
    if (parts.size() == 0) return {};
    std::vector<std::string> seen;
    for (JsonObjectConst part : parts) {
      if (!part["id"].is<const char *>())
        return ConfigurationResult{400, "controlador sin id"};
      const std::string id = part["id"].as<const char *>();
      if (id.empty()) return ConfigurationResult{400, "controlador sin id"};
      if (std::find(seen.begin(), seen.end(), id) != seen.end())
        return ConfigurationResult{400, "controlador repetido: " + id};
      const bool existe = std::any_of(controllers.begin(), controllers.end(),
          [&](const ControllerConfig &c) { return c.id == id; });
      if (!existe) return ConfigurationResult{404, "no existe ese controlador"};
      if (!part["targets"].isUnbound() && !part["targets"].is<JsonArrayConst>())
        return ConfigurationResult{400, "controlador " + id + ": objetivos tiene que ser una lista"};
      seen.push_back(id);
    }
    list = controllers;
    for (JsonObjectConst part : parts) {
      if (part["targets"].isUnbound()) continue;
      const std::string id = part["id"].as<const char *>();
      auto it = std::find_if(list.begin(), list.end(), [&](const ControllerConfig &c) { return c.id == id; });
      JsonDocument doc;
      write_controllers(doc.to<JsonObject>(), std::vector<ControllerConfig>{*it});
      doc["controllers"][0]["targets"].set(part["targets"]);
      std::vector<ControllerConfig> one;
      if (!read_controllers(doc.as<JsonObjectConst>(), one, error) || one.size() != 1u)
        return ConfigurationResult{400, error.empty() ? "controlador " + id + ": objetivos tiene que ser una lista" : error};
      *it = std::move(one[0]);
    }
  } else if (!read_controllers(req, list, error)) {
    return ConfigurationResult{400, error};
  } else {
    // El aire lo maneja la página Aire: un ambiente nuevo no lo toma. Uno guardado antes se carga sin efecto.
    for (const auto &c : list)
      for (const auto &o : c.outputs)
        if (o.role == "aire")
          return ConfigurationResult{400, "controlador " + c.id + ": el aire se maneja en la página Aire, no en un ambiente"};
  }
  for (const auto &c : list) {
    if (c.enabled && c.source.points.empty())
      return ConfigurationResult{400, "controlador " + c.id + ": elegir una fuente de medición"};
    for (const auto &point : c.source.points) {
      if (point.empty() || point.size() > 64)
        return ConfigurationResult{400, "controlador " + c.id + ": punto de medición no válido"};
    }
  }
  const std::string clash = controllers_clash(list, phases.phases());
  if (!clash.empty())
    return ConfigurationResult{400, clash};
  // Quitar un controlador que una regla usa: 409 con el nombre de la regla; nada cambia.
  for (const auto &old : controllers) {
    bool sigue = false;
    for (const auto &c : list) sigue = sigue || c.id == old.id;
    const std::string uso = sigue ? std::string() : rule_using_controller(rules, old.id);
    if (!uso.empty()) return ConfigurationResult{409, uso};
  }
  // Un ambiente de CO2 que sube no se arma sin un sensor de CO2 en la sala; el que ya subía lo conserva.
  const auto sube = [](const ControllerConfig &c) {
    return c.variable == Variable::CO2 && std::any_of(c.outputs.begin(), c.outputs.end(),
        [](const ControllerOutput &o) { return o.direction == Direction::RAISES; });
  };
  for (const auto &c : list) {
    if (!sube(c)) continue;
    const bool ya = std::any_of(controllers.begin(), controllers.end(),
        [&](const ControllerConfig &old) { return old.id == c.id && sube(old); });
    if (!ya && !co2_sensor_linked)
      return ConfigurationResult{400, "controlador " + c.id + ": sin un sensor de CO2 en la sala no se arma un ambiente "
                               "de CO2 que lo suba: dar de alta primero el sensor de CO2"};
  }
  // Una fuente se rechaza sólo si es nueva o cambió. El mismo id, la misma variable y un punto que
  // ya estaba se conservan aunque haya dejado de publicar: si no, no se puede guardar ningún ambiente.
  for (const auto &c : list) {
    for (const auto &point : c.source.points) {
      if (catalog.supports(point, c.variable)) continue;
      const bool ya = std::any_of(controllers.begin(), controllers.end(), [&](const ControllerConfig &old) {
        return old.id == c.id && old.variable == c.variable &&
            std::any_of(old.source.points.begin(), old.source.points.end(),
                        [&](const std::string &p) { return p == point; });
      });
      if (!ya)
        return ConfigurationResult{400, "controlador " + c.id + ": la fuente " + point +
            " no ofrece la magnitud " + to_string(c.variable)};
    }
  }
  // Las claves de `keys` tienen que ser salidas confirmadas de su rol. Una clave que el controlador ya tenía se conserva
  // aunque haya dejado de estar disponible, igual que las fuentes; si no, no se puede sacar un aire roto.
  for (const auto &c : list) {
    for (const auto &o : c.outputs) {
      if (!o.keys) continue;
      const auto role = catalog.role_outputs.find(o.role);
      for (const auto &key : *o.keys) {
        if (role != catalog.role_outputs.end() && role->second.count(key)) continue;
        const bool ya = std::any_of(controllers.begin(), controllers.end(), [&](const ControllerConfig &old) {
          return old.id == c.id && std::any_of(old.outputs.begin(), old.outputs.end(), [&](const ControllerOutput &oo) {
            return oo.role == o.role && oo.keys && std::find(oo.keys->begin(), oo.keys->end(), key) != oo.keys->end();
          });
        });
        if (!ya)
          return ConfigurationResult{400, "controlador " + c.id + ": la salida " + key +
              " no es una salida confirmada del rol " + o.role};
      }
    }
  }
  controllers = list;
  effects.persist_controllers();
  effects.apply();
  return {};
}

ConfigurationResult detail::update_rules(JsonObjectConst req, std::vector<Rule> &rules, bool &factory_rules,
    const std::vector<ControllerConfig> &controllers, const PhaseTable &phases,
    const ConfigurationCatalog &catalog, RulesConfigurationEffects &effects) {
  std::string error;
  // Antes de read_rules: ese lector descarta la acción regar y el guardado la aceptaría en silencio.
  if (!rules_with_irrigate(req).empty()) return ConfigurationResult{400, "el riego se programa en Riego"};
  std::vector<Rule> list;
  if (!read_rules(req, list, error))
    return ConfigurationResult{400, error};
  for (auto &rule : list) {
    const auto previous = std::find_if(rules.begin(), rules.end(), [&](const Rule &r) { return r.id == rule.id; });
    if (previous == rules.end() || !previous->review) continue;
    for (JsonObjectConst item : req["rules"].as<JsonArrayConst>()) {
      if (item["id"].as<std::string>() != rule.id) continue;
      if (!item["review"].is<bool>() || item["review"].as<bool>()) {
        rule.review = true;
        rule.enabled = false;
      }
      break;
    }
  }
  // Referencias contra lo que existe ahora: un aviso por problema; se rechaza el guardado entero.
  const auto problems = rule_problems(list, controllers, phases, catalog);
  if (!problems.empty())
    return ConfigurationResult{400, problems.front()};
  // Con el nodo callado o recién reconectado no hay opciones contra qué validar: lo ya guardado sigue, lo nuevo no entra.
  for (const auto &rule : list) {
    if (!rule.enabled) continue;
    const auto previous = std::find_if(rules.begin(), rules.end(), [&](const Rule &r) { return r.id == rule.id; });
    for (const auto &a : rule.actions) {
      if (a.kind != ActionKind::SET_SETTING) continue;
      const auto *options = catalog.rule_options(a.output, a.entity);
      if (options != nullptr && !options->empty()) continue;
      if (previous != rules.end() && asks_setting(*previous, a.output, a.entity, a.value)) continue;
      return ConfigurationResult{400, a.output + " todavía no informó ese ajuste"};
    }
  }
  // Las plantillas ocultas no llegaron en el pedido: siguen en la sala hasta que existan sus salidas.
  std::vector<Rule> hidden;
  for (const auto &old : rules)
    if (hidden_factory_rule(old, rules, controllers, phases, catalog) &&
        std::none_of(list.begin(), list.end(), [&](const Rule &r) { return r.id == old.id; }))
      hidden.push_back(old);
  rules = list;
  rules.insert(rules.end(), hidden.begin(), hidden.end());
  factory_rules = false;
  effects.persist_rules();
  effects.apply();
  return {};
}

ConfigurationResult detail::enable_rule(JsonObjectConst req, std::vector<Rule> &rules,
    const std::vector<ControllerConfig> &controllers, const PhaseTable &phases,
    const ConfigurationCatalog &catalog, RulesConfigurationEffects &effects) {
  if (!req["on"].is<bool>()) return ConfigurationResult{400, "on tiene que ser true o false"};
  const std::string id = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
  auto found = std::find_if(rules.begin(), rules.end(), [&](const Rule &r) { return r.id == id; });
  if (found == rules.end()) return ConfigurationResult{404, "no existe esa regla"};
  const bool on = req["on"].as<bool>();
  if (on) {
    if (found->review) return ConfigurationResult{409, "revisar la regla antes de activarla"};
    const auto problems = rule_problems(rules, controllers, phases, catalog, id);
    if (!problems.empty()) return ConfigurationResult{400, problems.front()};
  }
  found->enabled = on;
  effects.persist_rules();
  effects.apply();
  return {};
}

void Master::RulesConfigurationAdapter::persist_rules() { this->master_.api_save_(this->context_, "rules"); }
void Master::RulesConfigurationAdapter::apply() { this->master_.apply_room_config_(); }

std::optional<ApiResponse> Master::api_control_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] std::string &error = c.error;
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };

  if (get && path == "/cp/api/controllers") {
    JsonDocument doc;
    write_controllers(doc.to<JsonObject>(), this->controllers_);
    // Conteo de hoy por controlador: sólo en la respuesta, nunca en la config guardada.
    for (JsonObject c : doc["controllers"].as<JsonArray>()) {
      for (const auto &ctrl : this->room_.controllers()) {
        if (ctrl.config().id != std::string(c["id"] | ""))
          continue;
        // Una franja recién empezada (menos de una hora) muestra la anterior completa: siempre hay un día y una noche.
        const DayCounts &counts = ctrl.today();
        const auto pick = [](const DayCount &cur, const DayCount &last) {
          return cur.total >= kMinBandMinutes || last.total == 0 ? cur : last;
        };
        const DayCount day = pick(counts.day, counts.last_day), night = pick(counts.night, counts.last_night);
        JsonObject today = c["today"].to<JsonObject>();
        today["day_in"] = day.in;
        today["day_total"] = day.total;
        today["night_in"] = night.in;
        today["night_total"] = night.total;
        break;
      }
    }
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/controllers") {
    ClimateConfigurationAdapter configuration(*this, c);
    const auto result = update_controllers(req, this->controllers_, this->room_.phases(), this->rules_,
                                            this->co2_sensor_linked_("", {}),
        configuration_catalog(this->registry_, this->gateway_, this->virtuals_, this->room_settings_.id), configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  if (get && path == "/cp/api/rules") {
    JsonDocument doc;
    write_rules(doc.to<JsonObject>(), visible_rules(this->rules_, this->controllers_, this->room_.phases(),
        configuration_catalog(this->registry_, this->gateway_, this->virtuals_, this->room_settings_.id)));
    if (this->factory_rules_) doc["factory_defaults"] = true;
    const auto switched = this->room_.rules().switched();
    for (JsonObject rule : doc["rules"].as<JsonArray>()) {
      const auto it = switched.find(rule["id"].as<std::string>());
      if (it != switched.end()) rule["running"] = it->second;
    }
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/rules") {
    RulesConfigurationAdapter configuration(*this, c);
    const auto result = update_rules(req, this->rules_, this->factory_rules_, this->controllers_,
        this->room_.phases(),
        configuration_catalog(this->registry_, this->gateway_, this->virtuals_, this->room_settings_.id), configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  if (post && path == "/cp/api/rules/enable") {
    RulesConfigurationAdapter configuration(*this, c);
    const auto result = enable_rule(req, this->rules_, this->controllers_, this->room_.phases(),
        configuration_catalog(this->registry_, this->gateway_, this->virtuals_, this->room_settings_.id), configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    this->room_.rules().release_enabled(req["id"].as<std::string>());  // lo que elige el usuario le gana a otra regla
    return ok();
  }
  return std::nullopt;
}

}  // namespace cp
