#include "master.h"
#include "hora_nodo.h"
#include "proto_zigbee2mqtt.h"
#include "proto_shelly_tasmota.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <limits>
#include <map>
#include <iterator>

#include "renames.h"
#include "signal_table.h"
#include "master_internal.h"

namespace cp {

using namespace detail;
using namespace master_detail;

namespace master_detail {

const char *const kNoSePisa = ": no se carga ni se pisa; actualizar el master o restaurar un respaldo de esta versión";

}  // namespace master_detail

using namespace master_detail;

namespace {

std::string output_role_name(const std::string &role) {
  if (role == "co2") return "CO₂";
  if (role == "co2_valvula") return "Válvula de CO₂";
  std::string name = role;
  for (char &c : name) if (c == '_') c = ' ';
  for (size_t i = 1; i < name.size(); ++i)
    if (name[i] >= '0' && name[i] <= '9' && name[i - 1] >= 'a' && name[i - 1] <= 'z') name.insert(i++, " ");
  if (!name.empty() && name[0] >= 'a' && name[0] <= 'z') name[0] = static_cast<char>(name[0] - 'a' + 'A');
  return name;
}

std::vector<Rule> default_rules() {
  Rule leak;
  leak.id = "fuga-de-luz";
  leak.name = "Fuga de luz";
  leak.enabled = false;  // plantilla: no corre ni bloquea nada hasta completarla y activarla
  leak.trigger.kind = TriggerKind::SENSOR;
  leak.trigger.key = "clima1/bh1750_23/lux";
  leak.trigger.value = 1000.0f;
  leak.trigger.sustain_ramp = true;
  Condition dim_off;
  dim_off.kind = ConditionKind::DEVICE;
  dim_off.output = "cp-potencia/luces_dim";
  dim_off.on = false;
  leak.conditions = {dim_off};
  Action lamps;
  lamps.output = "cp-potencia/lamparas";
  lamps.on = false;
  Action notice;
  notice.kind = ActionKind::NOTIFY;
  notice.text = "Fuga de luz: lámparas apagadas";
  leak.actions = {lamps, notice};

  Rule before_day;
  before_day.id = "lamparas-antes-del-dia";
  before_day.name = "Lámparas antes del día";
  before_day.enabled = false;
  before_day.trigger.kind = TriggerKind::LIGHT;
  before_day.trigger.offset_min = -5;
  lamps.on = true;
  before_day.actions = {lamps};
  return {leak, before_day};
}

// Rampa luces (s) del nodo de la luz regulable de la casa: el ajuste "Rampa luces" que mostró el nodo.
// 0 si todavía no llegó (el sostenido de rampa usa entonces 2 min).
uint32_t rampa_luces_s(const DeviceGateway &gateway, const RoomConfig &config) {
  for (const auto &key : config.dimmable_outputs) {
    const auto source = config.output_sources.find(key);
    if (source == config.output_sources.end()) continue;
    const auto *settings = gateway.settings_of(source->second.device);
    if (settings == nullptr) continue;
    const auto ajuste = settings->find("number/Rampa luces");
    if (ajuste != settings->end() && std::isfinite(ajuste->second.value) && ajuste->second.value > 0.0f)
      return static_cast<uint32_t>(ajuste->second.value);
  }
  return 0;
}

bool dimmable_light(const Device &device, const EntityLink &link, const std::string &room) {
  // El driver ESPHome implementa DIM para light/. No hay otro driver de brillo en cp_core. La tilde
  // Regulable (link.dimmable) la puede sacar: esa luz queda de prender y apagar.
  return device.status == DeviceStatus::CONFIRMED && device.room == room && link.dimmable &&
         device.driver == DriverKind::ESPHOME && link.role == "luz" && link.entity.compare(0, 6, "light/") == 0;
}

// Roles con nombre fijo que arman el riego y la luz de la sala.
constexpr const char *kRolePump = "bomba";
constexpr const char *kRoleFlow = "flujo";
constexpr const char *kRoleLightSensor = "luz_sensor";

// Quita las acciones de riego de las reglas y devuelve un aviso por cada una para config_errors.
// Una regla que se queda sin acciones se quita: read_rules no admite reglas vacías.
std::vector<std::string> quitar_riego(std::vector<Rule> &rules, const std::vector<std::string> &outputs) {
  std::vector<std::string> avisos;
  for (auto r = rules.begin(); r != rules.end();) {
    auto &actions = r->actions;
    for (auto a = actions.begin(); a != actions.end();) {
      if (sobre_riego(*a, outputs)) {
        avisos.push_back("regla " + r->id + ": se quitó " + a->output + "; el riego se maneja en Riego");
        a = actions.erase(a);
      } else {
        ++a;
      }
    }
    if (actions.empty()) {
      avisos.push_back("regla " + r->id + ": no le queda ninguna acción; se quita");
      r = rules.erase(r);
    } else {
      ++r;
    }
  }
  return avisos;
}

// Arranque: una lista se carga ítem por ítem. Cada ítem se prueba junto con los que ya entraron, así también
// caen los repetidos y los que dependen de otro; el que no pasa sale de `kept` y su motivo va a `skipped`.
template <typename Read>
void keep_valid_items(JsonObjectConst root, const char *key, Read read, JsonDocument &kept, std::string &skipped) {
  kept.to<JsonObject>();
  if (!root[key].is<JsonArrayConst>()) return;  // el lector avisa que falta la lista
  JsonArray list = kept[key].to<JsonArray>();
  size_t index = 0;
  for (JsonObjectConst item : root[key].as<JsonArrayConst>()) {
    list.add(item);
    std::string error;
    if (!read(kept.as<JsonObjectConst>(), error)) {
      list.remove(list.size() - 1);
      skipped += "ítem " + std::to_string(index) + ": " + error + "; ";
    }
    ++index;
  }
}

// Fases al arrancar: cada fase se valida sola y se saltea la que no pasa o repite nombre. Si se cae la activa,
// queda la primera que entró; si se cae la programada, se descarta la programación.
void keep_valid_phases(JsonObjectConst root, JsonDocument &kept, std::string &skipped) {
  kept.to<JsonObject>();
  if (!root["phases"].is<JsonArrayConst>()) return;  // read_phases avisa que falta la lista
  if (root["advanced"].is<bool>()) kept["advanced"] = root["advanced"];
  for (const char *key : {"automatic", "gradient"})
    if (!root[key].isUnbound()) kept[key].set(root[key]);
  if (!root["cycle"].isUnbound()) kept["cycle"].set(root["cycle"]);
  JsonArray list = kept["phases"].to<JsonArray>();
  std::vector<std::string> names;
  for (JsonObjectConst item : root["phases"].as<JsonArrayConst>()) {
    Phase p;
    std::string error;
    if (!read_phase(item, p, error)) {
      skipped += "fase: " + error + "; ";
      continue;
    }
    if (std::find(names.begin(), names.end(), p.name) != names.end()) {
      skipped += "fase repetida: " + p.name + "; ";
      continue;
    }
    names.push_back(p.name);
    list.add(item);
  }
  if (names.empty()) return;
  const auto listed = [&names](const std::string &name) {
    return std::find(names.begin(), names.end(), name) != names.end();
  };
  if (root["active"].is<const char *>()) {
    const std::string active = root["active"].as<const char *>();
    if (listed(active)) {
      kept["active"] = active;
    } else {
      skipped += "fase activa \"" + active + "\" no se cargó; queda \"" + names.front() + "\"; ";
      kept["active"] = names.front();
    }
  }
  const JsonVariantConst scheduled = root["scheduled"];
  if (!scheduled.isNull()) {
    const std::string name = scheduled["name"] | "";
    const std::string on = scheduled["on"] | "";
    const std::string at = scheduled["at"] | "";
    int32_t day = 0, minute = 0;
    if (scheduled.is<JsonObjectConst>() && listed(name) && parse_phase_date(on, day) &&
        (at.empty() || parse_phase_time(at, minute)))
      kept["scheduled"] = scheduled;
    else
      skipped += "programación de fase \"" + name + "\" descartada; ";
  }
}

}  // namespace

namespace detail {

// Sin tocar = la misma definición que de fábrica; activarla o ponerla en revisión no cuenta como tocarla.
bool hidden_factory_rule(const Rule &rule, const std::vector<Rule> &rules, const std::vector<ControllerConfig> &controllers,
                         const PhaseTable &phases, const ConfigurationCatalog &catalog) {
  if (rule.enabled || rule.review) return false;
  const auto form = [](Rule r) {
    r.enabled = false;
    JsonDocument doc;
    write_rules(doc.to<JsonObject>(), {r});
    return to_json(doc);
  };
  for (const Rule &factory : default_rules()) {
    if (factory.id != rule.id) continue;
    return form(factory) == form(rule) && !rule_problems(rules, controllers, phases, catalog, rule.id).empty();
  }
  return false;
}

std::vector<Rule> visible_rules(const std::vector<Rule> &rules, const std::vector<ControllerConfig> &controllers,
                                const PhaseTable &phases, const ConfigurationCatalog &catalog) {
  std::vector<Rule> out;
  for (const auto &rule : rules)
    if (!hidden_factory_rule(rule, rules, controllers, phases, catalog)) out.push_back(rule);
  return out;
}

namespace {
// El ícono es opcional: un cliente más nuevo puede enviar un valor que este master todavía no conoce.
std::string read_item_icon(JsonVariantConst value) {
  if (!value.is<const char *>()) return {};
  const std::string icon = value.as<std::string>();
  for (const auto *known : {"gota", "lampara", "aire", "termometro", "co2", "enchufe", "mano", "sol", "luna", "pausa"})
    if (icon == known) return icon;
  return {};
}

bool hidden_factory_shortcut(const SavedShortcut &shortcut, const Room &room) {
  for (const auto &factory : default_shortcuts()) {
    if (factory.id != shortcut.id) continue;
    if (factory.name != shortcut.name || factory.minutes != shortcut.minutes ||
        factory.actions.size() != shortcut.actions.size() || factory.icon != shortcut.icon) return false;
    for (size_t i = 0; i < factory.actions.size(); ++i) {
      const auto &a = factory.actions[i], &b = shortcut.actions[i];
      if (a.target != b.target || a.action != b.action || a.percent != b.percent) return false;
    }
    return std::any_of(shortcut.actions.begin(), shortcut.actions.end(),
                       [&](const ShortcutAction &a) { return !room.shortcut_target_exists(a.target); });
  }
  return false;
}
}  // namespace

std::vector<SavedShortcut> hidden_shortcuts(const std::vector<SavedShortcut> &shortcuts, const Room &room) {
  std::vector<SavedShortcut> out;
  for (const auto &shortcut : shortcuts)
    if (hidden_factory_shortcut(shortcut, room)) out.push_back(shortcut);
  return out;
}

std::vector<SavedShortcut> visible_shortcuts(const std::vector<SavedShortcut> &shortcuts, const Room &room) {
  std::vector<SavedShortcut> out;
  for (const auto &shortcut : shortcuts)
    if (!hidden_factory_shortcut(shortcut, room)) out.push_back(shortcut);
  return out;
}

void write_shortcuts(JsonObject root, const std::vector<SavedShortcut> &shortcuts) {
  auto list = root["shortcuts"].to<JsonArray>();
  for (const auto &shortcut : shortcuts) write_shortcut_definition(list.add<JsonObject>(), shortcut);
}

bool read_shortcuts(JsonObjectConst root, std::vector<SavedShortcut> &shortcuts, std::string &error) {
  const auto bad = [&error](const char *message) { error = message; return false; };
  if (!root["shortcuts"].is<JsonArrayConst>() || root["shortcuts"].size() > kMaxShortcuts)
    return bad("shortcuts debe ser una lista de hasta 4 atajos");
  std::vector<SavedShortcut> next;
  std::set<std::string> ids;
  for (JsonVariantConst item : root["shortcuts"].as<JsonArrayConst>()) {
    if (!item.is<JsonObjectConst>() || !item["id"].is<const char *>() ||
        !valid_device_key(item["id"].as<std::string>()) ||
        !ids.insert(item["id"].as<std::string>()).second)
      return bad("id de atajo inválido o repetido");
    if (!item["name"].is<const char *>()) return bad("nombre de atajo inválido");
    // Hasta la 0.9.1 el atajo de fábrica se llamaba «Estoy en el cuarto»: el guardado con ese nombre pasa al de ahora.
    // Se borra cuando ningún master conserve el nombre viejo.
    const std::string name = item["id"].as<std::string>() == "presencia" && item["name"].as<std::string>() == "Estoy en el cuarto"
                                 ? "Estoy en la sala" : item["name"].as<std::string>();
    if (name.empty() || name.size() > 96 || name.find_first_not_of(" \t\r\n") == std::string::npos)
      return bad("nombre de atajo vacío o mayor de 96 bytes");
    if (!item["minutes"].is<int>() || item["minutes"].is<bool>() ||
        item["minutes"].as<int>() < kAtajoMinMinutos || item["minutes"].as<int>() > kAtajoMaxMinutos)
      return bad("minutes entero entre 1 y 1440");
    if (!item["actions"].is<JsonArrayConst>() || item["actions"].size() > 8)
      return bad("actions debe ser una lista de hasta 8 destinos");
    SavedShortcut shortcut{item["id"].as<std::string>(), name, item["minutes"].as<int>(), {}, read_item_icon(item["icon"])};
    std::set<std::string> targets;
    for (JsonVariantConst action : item["actions"].as<JsonArrayConst>()) {
      if (!action.is<JsonObjectConst>() || !action["target"].is<const char *>() || !action["do"].is<const char *>())
        return bad("acción de atajo inválida");
      const std::string target = action["target"].as<std::string>(), op = action["do"].as<std::string>();
      const bool off_only = target == "co2" || target == "riego";
      const bool light = target == "luz";
      const bool switchable = target == "extractor" || target == "ventilador" || target == "deshumidificador" ||
                              target == "humidificador" || target == "calefactor";
      if (!targets.insert(target).second || (!off_only && !light && !switchable) ||
          (op != "off" && !(switchable && op == "on") && !(light && (op == "level" || op == "on"))))
        return bad("destino repetido o acción no permitida para ese destino");
      int percent = 0;
      // `on` de luz exige porcentaje: prende y deja la luz en ese nivel. En un relé el nivel se ignora.
      if (op == "level" || (light && op == "on")) {
        if (!action["percent"].is<int>() || action["percent"].is<bool>() ||
            action["percent"].as<int>() < 1 || action["percent"].as<int>() > 100)
          return bad("percent entero entre 1 y 100");
        percent = action["percent"].as<int>();
      } else if (op == "on" && !action["percent"].isNull() && action["percent"].as<int>() != 0) {
        return bad("percent sólo va con luz regulable");
      }
      shortcut.actions.push_back({target, op, percent});
    }
    next.push_back(std::move(shortcut));
  }
  shortcuts = std::move(next);
  return true;
}

bool read_saved_tasks(JsonVariantConst value, std::vector<SavedTask> &tasks, std::string &error) {
  if (!value.is<JsonArrayConst>()) { error = "tasks tiene que ser una lista"; return false; }
  std::vector<SavedTask> parsed;
  std::set<std::string> ids;
  for (JsonVariantConst item : value.as<JsonArrayConst>()) {
    if (!item.is<JsonObjectConst>()) { error = "cada tarea tiene que ser un objeto"; return false; }
    const std::string id = item["id"].is<const char *>() ? item["id"].as<const char *>() : "";
    const std::string name = item["name"].is<const char *>() ? item["name"].as<const char *>() : "";
    const std::string path = item["path"].is<const char *>() ? item["path"].as<const char *>() : "";
    const JsonVariantConst body = item["body"];
    if (id.empty() || name.empty() || (path != "manual" && path != "irrigate") || !body.is<JsonObjectConst>()) {
      error = "cada tarea necesita id, name, path manual o irrigate y body objeto";
      return false;
    }
    if (!ids.insert(id).second) { error = "id de tarea repetido: " + id; return false; }
    const JsonObjectConst request = body.as<JsonObjectConst>();
    if (path == "manual") {
      if (!request["output"].is<const char *>() || std::string(request["output"].as<const char *>()).empty() ||
          !request["on"].is<bool>()) {
        error = "tarea manual necesita output y on";
        return false;
      }
      const JsonVariantConst minutes = request["minutes"];
      if (!minutes.isUnbound() && (!minutes.is<float>() || minutes.is<bool>() || !std::isfinite(minutes.as<float>()) ||
          minutes.as<float>() < 0.0f || minutes.as<float>() > 10080.0f)) {
        error = "minutos manuales fuera de rango";
        return false;
      }
      const JsonVariantConst temp = request["temp"];
      if (!temp.isUnbound() && !temp.isNull() && (!temp.is<float>() || temp.is<bool>() ||
          !std::isfinite(temp.as<float>()) || temp.as<float>() < kTempMinC || temp.as<float>() > kTempMaxC)) {
        error = "temperatura manual inválida";
        return false;
      }
      const JsonVariantConst mode = request["mode"];
      if (!mode.isUnbound() && !mode.isNull() && !mode.is<const char *>()) {
        error = "modo manual inválido";
        return false;
      }
    } else {
      // path "irrigate": {zone 1..kProgramZones, seconds 1..86400 o ml > 0}, exactamente uno de seconds/ml.
      const JsonVariantConst zone = request["zone"], seconds = request["seconds"], ml = request["ml"];
      const bool has_seconds = !seconds.isUnbound(), has_ml = !ml.isUnbound();
      if (!zone.is<int>() || zone.is<bool>() || zone.as<int>() < 1 || zone.as<int>() > kProgramZones ||
          has_seconds == has_ml) {
        error = "tarea de riego necesita zona 1 a 8 y exactamente segundos o ml";
        return false;
      }
      if (has_seconds && (!seconds.is<float>() || seconds.is<bool>() || !std::isfinite(seconds.as<float>()) ||
          seconds.as<float>() < 1.0f || seconds.as<float>() > 86400.0f)) {
        error = "segundos de riego fuera de rango";
        return false;
      }
      if (has_ml && (!ml.is<float>() || ml.is<bool>() || !std::isfinite(ml.as<float>()) || ml.as<float>() <= 0.0f)) {
        error = "ml de riego inválidos";
        return false;
      }
    }
    SavedTask task{id, name, path, {}};
    task.review = item["review"] | false;
    task.icon = read_item_icon(item["icon"]);
    serializeJson(body, task.body_json);
    parsed.push_back(std::move(task));
  }
  tasks = std::move(parsed);
  return true;
}

void write_saved_tasks(JsonArray target, const std::vector<SavedTask> &tasks) {
  for (const auto &task : tasks) {
    JsonObject item = target.add<JsonObject>();
    item["id"] = task.id; item["name"] = task.name; item["path"] = task.path;
    if (task.review) item["review"] = true;
    if (!task.icon.empty()) item["icon"] = task.icon;
    JsonDocument body;
    if (!deserializeJson(body, task.body_json) && body.is<JsonObjectConst>())
      item["body"].set(body.as<JsonVariantConst>());
    else
      item["body"].to<JsonObject>();
  }
}

// Vistas del gráfico: el master las guarda para que se vean desde cualquier dispositivo. De cada una sólo mira
// id, nombre y keys; el resto (puntos, eventos, rango) es de la web y vuelve tal cual.

bool read_saved_views(JsonVariantConst value, std::vector<std::string> &views, std::string &error) {
  if (!value.is<JsonArrayConst>()) { error = "views tiene que ser una lista"; return false; }
  if (value.size() > kMaxViews) { error = "hasta 10 vistas"; return false; }
  std::vector<std::string> parsed;
  std::set<std::string> ids;
  for (JsonVariantConst item : value.as<JsonArrayConst>()) {
    const std::string id = item["id"].is<const char *>() ? item["id"].as<const char *>() : "";
    const std::string name = item["nombre"].is<const char *>() ? item["nombre"].as<const char *>() : "";
    bool keys = item["keys"].is<JsonArrayConst>();
    if (keys) for (JsonVariantConst k : item["keys"].as<JsonArrayConst>()) keys = keys && k.is<const char *>();
    if (!item.is<JsonObjectConst>() || id.empty() || id.size() > 32 ||
        name.find_first_not_of(" \t\r\n") == std::string::npos || !keys) {
      error = "cada vista necesita id de hasta 32 bytes, nombre y keys como lista de textos";
      return false;
    }
    if (!ids.insert(id).second) { error = "id de vista repetido: " + id; return false; }
    std::string json;
    serializeJson(item, json);
    if (json.size() > kMaxViewBytes) { error = "cada vista admite hasta 1024 bytes"; return false; }
    parsed.push_back(std::move(json));
  }
  views = std::move(parsed);
  return true;
}

bool read_saved_screen(JsonVariantConst value, std::string &screen, std::string &error) {
  if (value.isUnbound()) { screen.clear(); return true; }
  if (!value.is<JsonObjectConst>() || measureJson(value) > 2048) {
    error = "pantalla tiene que ser un objeto de hasta 2048 bytes";
    return false;
  }
  screen.clear();
  serializeJson(value, screen);
  return true;
}

void write_saved_views(JsonArray target, const std::vector<std::string> &views) {
  for (const auto &json : views) {
    JsonDocument view;
    if (!deserializeJson(view, json)) target.add(view.as<JsonVariantConst>());
  }
}

std::string to_json(const JsonDocument &doc) {
  std::string out;
  serializeJson(doc, out);
  return out;
}

std::string query_param(const std::string &query, const std::string &name, bool *present) {
  if (present != nullptr) *present = false;
  size_t pos = 0;
  while (pos <= query.size()) {
    const size_t amp = query.find('&', pos);
    const std::string part = query.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
    const size_t eq = part.find('=');
    if (part.substr(0, eq) == name && eq != std::string::npos) {
      if (present != nullptr) *present = true;
      std::string value;
      const std::string raw = part.substr(eq + 1);
      for (size_t i = 0; i < raw.size(); i++) {
        if (raw[i] == '%' && i + 2 < raw.size()) {
          value.push_back(static_cast<char>(strtol(raw.substr(i + 1, 2).c_str(), nullptr, 16)));
          i += 2;
        } else {
          value.push_back(raw[i] == '+' ? ' ' : raw[i]);
        }
      }
      return value;
    }
    if (amp == std::string::npos)
      break;
    pos = amp + 1;
  }
  return "";
}

bool unsigned_number(const std::string &s, uint64_t &out, uint64_t max) {
  if (s.empty()) return false;
  uint64_t n = 0;
  for (char c : s) {
    if (c < '0' || c > '9' || static_cast<uint64_t>(c - '0') > max ||
        n > (max - static_cast<uint64_t>(c - '0')) / 10) return false;
    n = n * 10 + static_cast<uint64_t>(c - '0');
  }
  out = n; return true;
}

// Registra la pasada de un cambio de fase: fase distinta, suma una entrada. Misma fase (reinicio o reprogramación
// a la fase activa): no suma; sólo sincroniza la fecha de la última entrada con started_on de la activa.
void record_pass(PhaseTable &phases, const std::string &previous, const Phase &p) {
  if (p.name != previous) {
    // Dos cambios el mismo día: la pasada que cierra empezó hoy y no dura nada, así que se quita (no queda una de 0 días
    // con el rango invertido). Si se vuelve a la fase de la pasada anterior, esa sigue abierta.
    std::vector<CycleEntry> cycle = phases.cycle();
    if (!p.started_on.empty() && !cycle.empty() && cycle.back().phase == previous && cycle.back().started_on == p.started_on) {
      cycle.pop_back();
      phases.replace_cycle(cycle);
      if (!cycle.empty() && cycle.back().phase == p.name) return;
    }
    phases.add_cycle_entry(CycleEntry{p.name, p.started_on});
    return;
  }
  std::vector<CycleEntry> cycle = phases.cycle();
  // Historial vacío: la primera activación (aunque sea la fase que ya estaba activa) es la pasada.
  // Con historial, la misma fase no suma; sólo se sincroniza la fecha si cambió.
  if (cycle.empty()) {
    if (!p.started_on.empty()) phases.add_cycle_entry(CycleEntry{p.name, p.started_on});
    return;
  }
  if (cycle.back().phase != p.name || cycle.back().started_on == p.started_on) return;
  cycle.back().started_on = p.started_on;
  phases.replace_cycle(cycle);
}

// Se valida la lista completa propuesta; el arranque por items conserva su contrato anterior.
bool rule_references_valid(const std::vector<Rule> &rules, std::string &error) {
  std::set<std::string> ids;
  for (const auto &rule : rules) ids.insert(rule.id);
  for (const auto &rule : rules) {
    for (const auto &action : rule.actions) {
      if (action.kind == ActionKind::ENABLE_RULE && !ids.count(action.rule)) {
        error = "regla " + rule.id + ": referencia a regla inexistente: " + action.rule;
        return false;
      }
    }
  }
  return true;
}

namespace {
// Nombre con el que se muestra la regla; sin nombre, su id.
std::string rule_label(const Rule &rule) { return rule.name.empty() ? rule.id : rule.name; }

// Cambiar objetivo: mismos límites que read_controllers (VPD sin el 0); CO2 de 0 a 5000 ppm.
bool objetivo_en_rango(Variable variable, float value) {
  switch (variable) {
    case Variable::TEMP: return value >= 0.0f && value <= 50.0f;
    case Variable::RH: return value >= 1.0f && value <= 100.0f;
    case Variable::VPD: return value > 0.0f && value <= 5.0f;
    case Variable::CO2: return value >= 0.0f && value <= 5000.0f;
    default: return true;
  }
}

const char *rango_texto(Variable variable) {
  switch (variable) {
    case Variable::TEMP: return "T (0-50)";
    case Variable::RH: return "HR (1-100)";
    case Variable::VPD: return "VPD (mayor que 0 y hasta 5)";
    case Variable::CO2: return "CO2 (0-5000)";
    default: return "";
  }
}

std::string numero(float value) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", static_cast<double>(value));
  return buf;
}
}  // namespace

std::vector<std::string> rule_problems(const std::vector<Rule> &rules, const std::vector<ControllerConfig> &controllers,
                                       const PhaseTable &phases, const ConfigurationCatalog &catalog,
                                       const std::string &selected) {
  std::vector<std::string> problems;
  std::set<std::string> ids;
  std::map<std::string, const Rule *> by_id;
  std::vector<const Rule *> pending;
  for (const auto &rule : rules) {
    ids.insert(rule.id);
    by_id[rule.id] = &rule;
    // Sin «selected» se validan sólo las reglas activas: una desactivada puede estar incompleta.
    if (selected.empty() ? rule.enabled : rule.id == selected) pending.push_back(&rule);
  }
  std::set<std::string> checked;
  const auto sensor_problem = [&](const Rule &rule, const std::string &key) {
    if (!catalog.sensors.count(key))
      problems.push_back("regla " + rule_label(rule) + ": falta el sensor " + key);
  };
  const auto output_problem = [&](const Rule &rule, const std::string &output) {
    if (!output.empty() && !catalog.outputs.count(output))
      problems.push_back("regla " + rule_label(rule) + ": la salida " + output + " no es un equipo confirmado");
  };
  const auto phase_problem = [&](const Rule &rule, const std::string &phase) {
    if (!phase.empty() && phases.find(phase) == nullptr)
      problems.push_back("regla " + rule_label(rule) + ": la fase " + phase + " no existe");
  };
  for (size_t i = 0; i < pending.size(); ++i) {
    const Rule &rule = *pending[i];
    if (!checked.insert(rule.id).second) continue;
    if (rule.trigger.kind == TriggerKind::SENSOR) sensor_problem(rule, rule.trigger.key);
    if (rule.trigger.kind == TriggerKind::DEVICE) output_problem(rule, rule.trigger.output);
    for (const auto &condition : rule.conditions) {
      if (condition.kind == ConditionKind::SENSOR) sensor_problem(rule, condition.key);
      if (condition.kind == ConditionKind::DEVICE) output_problem(rule, condition.output);
      if (condition.kind == ConditionKind::PHASE) phase_problem(rule, condition.phase);
    }
    for (const auto &action : rule.actions) {
      switch (action.kind) {
        case ActionKind::SWITCH:
        case ActionKind::DIM:
        case ActionKind::IR:
          if (!action.group.empty()) {
            const auto group = catalog.output_groups.find(action.group);
            if (action.kind != ActionKind::SWITCH || group == catalog.output_groups.end() || group->second.empty())
              problems.push_back("regla " + rule_label(rule) + ": el grupo " + action.group + " no tiene salidas Otro confirmadas");
            break;
          }
          output_problem(rule, action.output);
          if (sobre_riego(action, catalog.irrigation_outputs))
            problems.push_back("regla " + rule_label(rule) + ": el riego se maneja en Riego");
          else if (catalog.outputs.count(action.output)) {
            if (action.kind == ActionKind::DIM && !catalog.dimmable_outputs.count(action.output))
              problems.push_back("regla " + rule_label(rule) + ": la salida " + action.output + " no admite DIM");
            if (action.kind == ActionKind::IR && !catalog.climate_outputs.count(action.output))
              problems.push_back("regla " + rule_label(rule) + ": la salida " + action.output + " no admite IR");
          }
          break;
        case ActionKind::ENABLE_RULE:
          if (!ids.count(action.rule))
            problems.push_back("regla " + rule_label(rule) + ": referencia a regla inexistente: " + action.rule);
          else if (action.on) pending.push_back(by_id.at(action.rule));
          break;
        case ActionKind::SET_TARGET: {
          const ControllerConfig *controller = nullptr;
          for (const auto &c : controllers)
            if (c.id == action.controller) controller = &c;
          if (controller == nullptr)
            problems.push_back("regla " + rule_label(rule) + ": el controlador " + action.controller + " no existe");
          phase_problem(rule, action.phase);
          if (controller == nullptr) break;
          for (const float value : {action.day, action.night}) {
            if (!std::isnan(value) && !objetivo_en_rango(controller->variable, value))
              problems.push_back("regla " + rule_label(rule) + ": objetivo " + numero(value) +
                                 " fuera del rango de " + rango_texto(controller->variable));
          }
          break;
        }
        case ActionKind::SET_SETTING: {
          output_problem(rule, action.output);
          if (!catalog.outputs.count(action.output)) break;
          const auto *options = catalog.rule_options(action.output, action.entity);
          if (options == nullptr)
            problems.push_back("regla " + rule_label(rule) + ": una regla no puede cambiar " + action.entity + " en " +
                               action.output);
          // Sin opciones el nodo todavía no las publicó: no es un error de la regla.
          else if (!options->empty() && std::find(options->begin(), options->end(), action.value) == options->end())
            problems.push_back("regla " + rule_label(rule) + ": " + action.output + " no tiene la opción " + action.value);
          break;
        }
        case ActionKind::NOTIFY:
          break;
      }
    }
  }
  return problems;
}

std::string rule_using_controller(const std::vector<Rule> &rules, const std::string &controller) {
  for (const auto &rule : rules) {
    for (const auto &action : rule.actions) {
      if (action.kind == ActionKind::SET_TARGET && action.controller == controller)
        return "regla " + rule_label(rule) + ": usa el controlador " + controller + "; quitarlo de la regla antes";
    }
  }
  return "";
}

std::string rule_using_phase(const std::vector<Rule> &rules, const std::string &phase) {
  if (phase.empty()) return "";
  for (const auto &rule : rules) {
    for (const auto &condition : rule.conditions) {
      if (condition.kind == ConditionKind::PHASE && condition.phase == phase)
        return "regla " + rule_label(rule) + ": usa la fase " + phase + "; quitarla de la regla antes";
    }
    for (const auto &action : rule.actions) {
      if (action.kind == ActionKind::SET_TARGET && action.phase == phase)
        return "regla " + rule_label(rule) + ": usa la fase " + phase + "; quitarla de la regla antes";
    }
  }
  return "";
}

bool rename_phase_in_rules(std::vector<Rule> &rules, const std::string &from, const std::string &to) {
  bool changed = false;
  for (auto &rule : rules) {
    for (auto &condition : rule.conditions)
      if (condition.kind == ConditionKind::PHASE && condition.phase == from) { condition.phase = to; changed = true; }
    for (auto &action : rule.actions)
      if (action.kind == ActionKind::SET_TARGET && action.phase == from) { action.phase = to; changed = true; }
  }
  return changed;
}

// "Regar" salió de las reglas (el riego se programa en Riego): ids de las reglas JSON que todavía la traen.
std::vector<std::string> rules_with_irrigate(JsonObjectConst root) {
  std::vector<std::string> ids;
  if (!root["rules"].is<JsonArrayConst>()) return ids;
  for (JsonObjectConst r : root["rules"].as<JsonArrayConst>()) {
    if (!r["do"].is<JsonArrayConst>()) continue;
    for (JsonObjectConst a : r["do"].as<JsonArrayConst>()) {
      if (a["kind"] == "irrigate") {
        ids.push_back(std::string(r["id"] | ""));
        break;
      }
    }
  }
  return ids;
}

// Salidas de riego de la sala: la primera bomba y la primera válvula de zona1..zona8 (mismo criterio que apply_room_config_).
std::vector<std::string> riego_outputs(const DeviceRegistry &registry, const std::string &room) {
  std::vector<std::string> out;
  for (const auto &role : registry.roles(room)) {
    const std::string &name = role.first;
    const bool zona = name.size() == 5 && name.compare(0, 4, "zona") == 0 && name[4] >= '1' && name[4] <= '8';
    if ((name == kRolePump || zona) && !role.second.empty()) out.push_back(role.second.front());
  }
  return out;
}

// switch o dim sobre una salida de riego: el riego se maneja en Riego, no en reglas.
bool sobre_riego(const Action &a, const std::vector<std::string> &outputs) {
  return !a.output.empty() && std::find(outputs.begin(), outputs.end(), a.output) != outputs.end();
}

bool signed_number(const std::string &s, int64_t &out) {
  if (s.empty()) return false;
  size_t pos = 0;
  const bool negative = s[0] == '-';
  if (negative && ++pos == s.size()) return false;
  const uint64_t limit = negative ? static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + 1U
                                  : static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
  uint64_t value = 0;
  for (; pos < s.size(); ++pos) {
    const char c = s[pos];
    if (c < '0' || c > '9') return false;
    const uint64_t digit = static_cast<uint64_t>(c - '0');
    if (value > (limit - digit) / 10U) return false;
    value = value * 10U + digit;
  }
  if (negative) {
    out = value == limit ? std::numeric_limits<int64_t>::min() : -static_cast<int64_t>(value);
  } else {
    out = static_cast<int64_t>(value);
  }
  return true;
}

}  // namespace detail

namespace master_detail {

void write_shortcut_definition(JsonObject out, const SavedShortcut &shortcut) {
  out["id"] = shortcut.id; out["name"] = shortcut.name; out["minutes"] = shortcut.minutes;
  if (!shortcut.icon.empty()) out["icon"] = shortcut.icon;
  auto actions = out["actions"].to<JsonArray>();
  for (const auto &action : shortcut.actions) {
    auto item = actions.add<JsonObject>();
    item["target"] = action.target; item["do"] = action.action;
    if (shortcut_sets_level(action)) item["percent"] = action.percent;
  }
}

}  // namespace master_detail

namespace {

bool secret_key(const std::string &key) {
  return key == "password" || key == "web_password" || key == "mqtt_password" || key == "telegram_token";
}

// Objetos por clave, arrays por índice. Ausencia se registra como null; los secretos nunca salen al log.
// Con qué campo se reconoce cada elemento de una lista de la config: el id (equipos, reglas, controladores) o la
// entidad (señales de un equipo). nullptr si a alguno le falta, si se repite o si los comunes cambiaron de orden.
const char *list_identity(JsonArrayConst before, JsonArrayConst after) {
  for (const char *field : {"id", "entity"}) {
    auto ids = [field](JsonArrayConst list, std::vector<std::string> &out) {
      for (JsonVariantConst v : list) {
        const char *id = v[field].as<const char *>();
        if (id == nullptr || *id == 0 || std::find(out.begin(), out.end(), id) != out.end()) return false;
        out.push_back(id);
      }
      return true;
    };
    std::vector<std::string> a, b;
    if (!ids(before, a) || !ids(after, b)) continue;
    auto common = [](const std::vector<std::string> &list, const std::vector<std::string> &other) {
      std::vector<std::string> out;
      for (const auto &id : list)
        if (std::find(other.begin(), other.end(), id) != other.end()) out.push_back(id);
      return out;
    };
    if (common(a, b) == common(b, a)) return field;
  }
  return nullptr;
}

void config_diff(JsonVariantConst before, JsonVariantConst after, const std::string &path, JsonArray changes,
                 bool secret = false) {
  if (before == after) return;
  if (before.is<JsonObjectConst>() && after.is<JsonObjectConst>()) {
    std::set<std::string> keys;
    for (JsonPairConst p : before.as<JsonObjectConst>()) keys.insert(p.key().c_str());
    for (JsonPairConst p : after.as<JsonObjectConst>()) keys.insert(p.key().c_str());
    for (const auto &key : keys)
      config_diff(before[key], after[key], path.empty() ? key : path + "/" + key, changes, secret_key(key));
  } else if (before.is<JsonArrayConst>() && after.is<JsonArrayConst>()) {
    // Por identidad, uno agregado o sacado en el medio es un solo cambio; por posición figurarían cambiados todos los
    // que le siguen. El número de la ruta es la posición nueva, o la vieja si se sacó.
    if (const char *field = list_identity(before, after)) {
      auto find = [field](JsonVariantConst list, JsonVariantConst item) {
        for (JsonVariantConst v : list.as<JsonArrayConst>())
          if (v[field] == item[field]) return v;
        return JsonVariantConst();
      };
      for (size_t i = 0; i < after.size(); ++i)
        config_diff(find(before, after[i]), after[i], path + "/" + std::to_string(i), changes);
      for (size_t i = 0; i < before.size(); ++i)
        if (find(after, before[i]).isNull())
          config_diff(before[i], JsonVariantConst(), path + "/" + std::to_string(i), changes);
    } else {
      for (size_t i = 0; i < std::max(before.size(), after.size()); ++i)
        config_diff(before[i], after[i], path + "/" + std::to_string(i), changes);
    }
  } else {
    auto c = changes.add<JsonObject>(); c["key"] = path;
    if (secret) { c["before"] = "***"; c["after"] = "***"; }
    else {
      // Un objeto agregado/eliminado puede contener contraseñas: redactar también esos subárboles.
      c["before"] = before; c["after"] = after;
    }
  }
}

void redact_config(JsonVariant value) {
  if (value.is<JsonObject>()) {
    for (JsonPair p : value.as<JsonObject>()) {
      if (secret_key(p.key().c_str())) p.value().set("***");
      else redact_config(p.value());
    }
  } else if (value.is<JsonArray>()) for (JsonVariant v : value.as<JsonArray>()) redact_config(v);
}

}  // namespace

std::string base64_encode(const std::string &data) {
  static const char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  size_t i = 0;
  while (i + 2 < data.size()) {
    const uint32_t n = (static_cast<uint8_t>(data[i]) << 16) | (static_cast<uint8_t>(data[i + 1]) << 8) |
                       static_cast<uint8_t>(data[i + 2]);
    out.push_back(TABLE[(n >> 18) & 63]);
    out.push_back(TABLE[(n >> 12) & 63]);
    out.push_back(TABLE[(n >> 6) & 63]);
    out.push_back(TABLE[n & 63]);
    i += 3;
  }
  if (i < data.size()) {
    uint32_t n = static_cast<uint8_t>(data[i]) << 16;
    if (i + 1 < data.size())
      n |= static_cast<uint8_t>(data[i + 1]) << 8;
    out.push_back(TABLE[(n >> 18) & 63]);
    out.push_back(TABLE[(n >> 12) & 63]);
    out.push_back(i + 1 < data.size() ? TABLE[(n >> 6) & 63] : '=');
    out.push_back('=');
  }
  return out;
}

bool Master::authorized(const std::string &authorization) const {
  if (!this->settings_.web_password_enabled)
    return true;
  return authorization == "Basic " + base64_encode("admin:" + this->settings_.web_password);
}

Master::Master(Store *store, DataLog *datalog, ClockSetter *clock_setter)
    : store_(store), datalog_(datalog), clock_setter_(clock_setter), room_(&io_adapter_, &notify_adapter_, &log_adapter_), rules_(default_rules()), shortcuts_(default_shortcuts()) {}

void Master::LogAdapter::append(const LogRecord &record) {
  auto &m = *this->master_;
  if (record.kind == LogKind::SENSOR && record.time_valid)
    m.chart_.add(record.id, record.epoch_s, std::strtof(record.value.c_str(), nullptr),
                 record.aggregate ? record.min : NAN, record.aggregate ? record.max : NAN, record.n);
  if (record.kind == LogKind::STATE) {
    m.recent_observed_.push_back(record);
    if (m.recent_observed_.size() > 256) m.recent_observed_.pop_front();
  }
  if (record.kind == LogKind::EVENT) {
    m.recent_events_.push_back(record);
    if (m.recent_events_.size() > 256) m.recent_events_.pop_front();
  }
  if (record.kind == LogKind::ACTION) {
    bool start = false;
    if (record.value == "on" || record.value == "off") {
      const bool on = record.value == "on";
      start = on && !m.action_on_[record.id];
      m.action_on_[record.id] = on;
    }
    m.history_.push_back({record, start});
    if (m.history_.size() > 256) m.history_.pop_front();
  }
  if (m.datalog_ != nullptr) m.datalog_->append(record);
}

void Master::event_(const std::string &id, const std::string &value, const std::string &cause,
                     const WallTime &wall, uint32_t now_ms, LogKind kind) {
  LogRecord r; r.kind = kind; r.time_valid = wall.valid; r.epoch_s = wall.valid ? wall.epoch_s : 0;
  r.day = wall.day; r.sec_of_day = wall.sec_of_day; r.ms = now_ms;
  r.id = id; r.value = value; r.cause = cause; this->log_adapter_.append(r);
}

void Master::preload_analysis_context(const WallTime &wall) {
  if (!wall.valid || this->analysis_seqs_loaded_) return;
  this->analysis_seqs_loaded_ = true;
  if (this->datalog_ == nullptr) return;
  const int64_t offset = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day - wall.epoch_s;
  for (int32_t day = wall.day - 2; day <= wall.day + 2; ++day) {
    this->datalog_->read_day(day, [&](const std::string &line) {
      LogRecord record;
      if (!read_csv_record(line, offset, record) || !record.time_valid || record.kind != LogKind::EVENT ||
          record.id != "analysis_context")
        return;
      JsonDocument saved;
      if (!deserializeJson(saved, record.value) && saved["v"].as<int>() == 1 && saved["seq"].is<uint64_t>()) {
        uint64_t &seq = this->analysis_seqs_[record.epoch_s];
        seq = std::max(seq, saved["seq"].as<uint64_t>());
      }
    });
  }
}

// Con la primera hora válida, antes del primer tick de la sala: el historial de avisos y «Hoy» de riego sobreviven al
// reinicio. Sin snapshot de avisos, migra las líneas EVENT con id == cause de ayer y hoy, en streaming y con sólo los
// últimos 128 en RAM; no toca lo activo ni Telegram. Riego: las marcas persistidas de hoy (store «riego_run»).
void Master::restore_after_boot_(const WallTime &wall) {
  this->history_restored_ = true;
  if (this->store_ != nullptr) {
    std::string raw;
    JsonDocument saved;
    std::vector<std::pair<int, uint32_t>> started;
    if (this->store_->read_status("riego_run", raw) == StoreRead::FOUND && !deserializeJson(saved, raw) &&
        saved["turns"].is<JsonArray>()) {
      for (JsonVariantConst item : saved["turns"].as<JsonArrayConst>()) {
        int zone = 0;
        unsigned minute = 0;
        if (item["day"].as<int32_t>() == wall.day && item["slot"].is<const char *>() &&
            sscanf(item["slot"].as<const char *>(), "prog:z%d:%u", &zone, &minute) == 2)
          started.emplace_back(zone, minute);
      }
    }
    if (!started.empty()) this->room_.restore_program_runs(wall, started);
  }
  if (this->datalog_ == nullptr || !this->datalog_->ready()) return;
  const int64_t offset = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day - wall.epoch_s;
  std::deque<Alerts::Event> found;
  int64_t last_epoch = 0;
  int32_t last_day = 0, last_sec = 0;
  for (int32_t day = wall.day - 1; day <= wall.day; ++day) {
    this->datalog_->read_day(day, [&](const std::string &line) {
      LogRecord r;
      if (!read_csv_record(line, offset, r) || !r.time_valid || r.epoch_s >= wall.epoch_s) return;
      if (r.epoch_s > last_epoch) { last_epoch = r.epoch_s; last_day = r.day; last_sec = r.sec_of_day; }
      if (this->alert_snapshot_loaded_ || r.kind != LogKind::EVENT || r.id.empty() || r.id != r.cause) return;
      found.push_back(Alerts::Event{r.id, r.value, 0, r.epoch_s, false, "", "", ""});
      if (found.size() > 128) found.pop_front();
    });
  }
  this->room_.alerts().restore_history(std::vector<Alerts::Event>(found.begin(), found.end()));
  // Una manual de antes del reinicio pudo arrancar en el minuto del último registro: la de ahora no repite su id.
  if (last_epoch != 0) this->room_.restore_manual_floor(run_uid(last_day, static_cast<uint32_t>(last_sec / 60), 15U));
  if (!this->alert_snapshot_loaded_ && !found.empty()) this->save_alert_history_();
  // Sin ningún registro previo es una instalación nueva: no hay reinicio que contar ni un «Historial (1)» que mostrar.
  if (last_epoch == 0) return;
  char text[96];
  int n = snprintf(text, sizeof(text), "El master arrancó a las %02d:%02d", wall.sec_of_day / 3600, wall.sec_of_day / 60 % 60);
  if (last_epoch != 0)
    snprintf(text + n, sizeof(text) - static_cast<size_t>(n), "; último registro %sa las %02d:%02d",
             last_day == wall.day ? "" : "ayer ", last_sec / 3600, last_sec / 60 % 60);
  this->room_.alerts().note("master-arranque", text, wall.epoch_s);
}

void Master::capture_analysis_context_(const WallTime &wall, uint32_t now_ms) {
  if (!wall.valid) return;
  JsonDocument context;
  context["v"] = 1;
  context["utc_offset_s"] = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day - wall.epoch_s;
  JsonObject phase = context["phase"].to<JsonObject>();
  const Phase &active = this->room_.phases().active();
  write_phase(phase, this->room_.phases().climate_phase(active, this->room_settings_.leaf_offset_c), this->room_settings_.leaf_offset_c, this->room_.ramp_day(active, wall));
  const int light_pct = this->room_.phases().light_pct(active, this->room_.ramp_day(active, wall));
  if (light_pct >= 1) phase["light_pct"] = light_pct;
  else phase.remove("light_pct");
  phase.remove("started_on");
  phase.remove("next");
  std::vector<ControllerConfig> effective_controllers;
  for (const auto &controller : this->room_.controllers())
    effective_controllers.push_back(controller.config());
  write_controllers(context["controllers"].to<JsonObject>(), effective_controllers);
  const std::string value = to_json(context);
  if (this->analysis_context_written_ && this->analysis_context_value_ == value &&
      this->analysis_context_day_ == wall.day)
    return;
  // Los empates persistidos se leen una sola vez (preload_analysis_context): releer varios días de CSV en cada
  // contexto tenía el tick, la API y el ping esperando el disco.
  if (!this->analysis_seqs_loaded_) this->preload_analysis_context(wall);
  uint64_t &seq = this->analysis_seqs_[wall.epoch_s];
  if (seq == std::numeric_limits<uint64_t>::max()) return;
  context["seq"] = ++seq;
  this->event_("analysis_context", to_json(context), "", wall, now_ms);
  this->analysis_context_written_ = true;
  this->analysis_context_day_ = wall.day;
  this->analysis_context_value_ = value;
}

void Master::config_event_(const std::string &before, const std::string &after, const std::string &actor,
                           const std::string &reason, const WallTime &wall, uint32_t now_ms) {
  JsonDocument old, current, event;
  deserializeJson(old, before); deserializeJson(current, after);
  event["actor"] = actor;
  if (!reason.empty()) event["reason"] = reason;
  config_diff(old["config"], current["config"], "", event["changes"].to<JsonArray>());
  // Un guardado sin cambios (p. ej. cada nivel temporal de luz) no deja evento: sería ruido en el log.
  if (event["changes"].size() == 0) return;
  redact_config(event["changes"]);
  this->event_("config", to_json(event), "config", wall, now_ms);
}

OutputReport Master::IoAdapter::expected_report(const Command &command) const {
  HttpRequest request;
  if (this->master_->gateway_.build_command(command, request)) return request.expected;
  // MQTT binario: conserva el contrato de on/off, sin fabricar parámetros climáticos.
  return DeviceIo::expected_report(command);
}

IrrigationAdmission Master::IoAdapter::admit_irrigation(const std::string &slot, int32_t day) {
  return this->master_->record_irrigation_(slot, day);
}

IrrigationAdmission Master::record_irrigation_(const std::string &slot, int32_t day) {
  if (this->store_ == nullptr)
    return IrrigationAdmission::ALLOW;  // Modo de prueba deliberado, sin promesa de persistencia.
  // Clave de 9 bytes: cabe en el límite de nombres de NVS. No es config exportable/importable.
  std::string raw;
  const StoreRead status = this->store_->read_status("riego_run", raw);
  if (status == StoreRead::READ_FAILED)
    return IrrigationAdmission::STORE_FAILED;
  using Mark = std::pair<std::string, int32_t>;
  std::set<Mark> marks;
  if (status == StoreRead::FOUND) {
    JsonDocument saved;
    if (deserializeJson(saved, raw) || !saved["v"].is<int>() || saved["v"].as<int>() != 1 ||
        !saved["turns"].is<JsonArray>())
      return IrrigationAdmission::STORE_FAILED;
    for (JsonVariantConst item : saved["turns"].as<JsonArrayConst>()) {
      if (!item.is<JsonObjectConst>() || !item["slot"].is<const char *>() ||
          !item["day"].is<int32_t>() || item["slot"].as<std::string>().empty())
        return IrrigationAdmission::STORE_FAILED;
      marks.emplace(item["slot"].as<std::string>(), item["day"].as<int32_t>());
    }
  }
  if (marks.count(Mark{slot, day}) != 0)
    return IrrigationAdmission::ALREADY_STARTED;
  // Hoy y ayer; conservar fechas futuras si el reloj retrocedió, para no borrar su protección.
  for (auto it = marks.begin(); it != marks.end();) {
    if (static_cast<int64_t>(it->second) < static_cast<int64_t>(day) - 1)
      it = marks.erase(it);
    else
      ++it;
  }
  marks.emplace(slot, day);
  JsonDocument next;
  next["v"] = 1;
  auto turns = next["turns"].to<JsonArray>();
  for (const auto &m : marks) {
    auto item = turns.add<JsonObject>();
    item["slot"] = m.first;
    item["day"] = m.second;
  }
  if (next.overflowed())
    return IrrigationAdmission::STORE_FAILED;
  // NvsStore confirma con nvs_commit; FileStore reemplaza el archivo propio. Falla => sin ON.
  return this->store_->save("riego_run", to_json(next)) ? IrrigationAdmission::ALLOW
                                                      : IrrigationAdmission::STORE_FAILED;
}

void Master::IoAdapter::rule_time_fired() { this->master_->persist_time_rules_(); }

// Marcas de día de las reglas de hora: se guardan al disparar (no en cada tick). Clave de 10 bytes (límite NVS: 15).
void Master::persist_time_rules_() {
  if (this->store_ == nullptr)
    return;  // Modo de prueba deliberado, sin promesa de persistencia.
  JsonDocument next;
  next["v"] = 1;
  auto marks = next["marks"].to<JsonArray>();
  for (const RulesEngine::FiredDay &mark : this->room_.rules().fired_days()) {
    auto item = marks.add<JsonObject>();
    item["rule"] = mark.rule;
    item["min"] = mark.minute_of_day;
    item["day"] = mark.day;
  }
  if (next.overflowed())
    return;
  this->store_->save("reglas_dia", to_json(next));
}

void Master::restore_time_rules_() {
  std::string raw;
  if (this->store_ == nullptr || !this->store_->load("reglas_dia", raw))
    return;
  JsonDocument saved;
  if (deserializeJson(saved, raw) || !saved["marks"].is<JsonArrayConst>())
    return;  // ilegible: queda sin marcas, como antes de guardarlas
  std::vector<RulesEngine::FiredDay> marks;
  for (JsonVariantConst item : saved["marks"].as<JsonArrayConst>()) {
    if (!item["rule"].is<const char *>() || !item["min"].is<int32_t>() || !item["day"].is<int32_t>())
      continue;
    marks.push_back(RulesEngine::FiredDay{item["rule"].as<std::string>(), item["min"].as<int32_t>(),
                                          item["day"].as<int32_t>()});
  }
  this->room_.rules().restore_fired_days(marks);
}

bool Master::IoAdapter::send(const Command &command, std::string &reason) {
  const Device *device = nullptr;
  const EntityLink *link = nullptr;
  if (this->master_->registry_.link_for_key(command.output, device, link) &&
      device->driver == DriverKind::ZIGBEE2MQTT) {
    return this->master_->zigbee_.enqueue(*device, *link, command, reason);
  }
  HttpRequest request;
  if (!this->master_->gateway_.build_command(command, request, &reason))
    return false;
  request.co2_off = command.shortcut && command.kind == CommandKind::SWITCH && !command.on &&
      this->master_->room_.is_co2_output(command.output);
  auto &pending = this->master_->tasmota_pulse_pending_;
  pending.erase(command.output);
  if (request.pulse_stage == HttpRequest::PulseStage::READ) {
    auto &tag = this->master_->tasmota_pulse_tag_;
    if (++tag == 0) ++tag;
    request.tag = tag;
    pending[command.output] = tag;
  }
  this->master_->outbox_.push_back(request);
  return true;
}

void Master::on_mqtt_message(const std::string &topic, const std::string &payload, const WallTime &wall_in, uint32_t now_ms) {
  const WallTime wall = this->effective_wall_(wall_in, now_ms);
  this->last_wall_ = wall; this->last_now_ms_ = now_ms;
  switch (this->zigbee_.on_message(topic, payload, wall, now_ms)) {
    case Zigbee2Mqtt::Applied::CATALOG:
      this->apply_room_config_();
      this->save_("devices");
      return;
    case Zigbee2Mqtt::Applied::STATE:
      this->persist_irrigation_active_(now_ms);
      return;
    case Zigbee2Mqtt::Applied::NONE:
      return;
  }
}

void Master::NotifyAdapter::notify(const std::string &text) {
  this->master_->delivery_.notify(this->master_->settings_, text, this->master_->last_now_ms_);
}

void Master::NotifyAdapter::notify_alert(const std::string &text, const std::string &key, uint32_t occurrence) {
  this->master_->delivery_.notify(this->master_->settings_, text, this->master_->last_now_ms_, key, occurrence);
}

bool Master::NotifyAdapter::configured() const {
  return telegram_configured(this->master_->settings_);
}

static void restore_light_level(Room &room, JsonObjectConst phases) {
  const auto pct = phases["phase_override_pct"];
  if (phases["active"].as<std::string>() == room.phases().active().name &&
      pct.is<int>() && pct.as<int>() >= 1 && pct.as<int>() <= 100)
    room.set_phase_light_override(pct.as<int>(), std::max<int64_t>(0, phases["phase_override_until"] | int64_t{0}));
}

void Master::begin() {
  this->load_alert_history_();
  this->load_irrigation_active_();
  this->load_aire_learning_();
  if (this->store_ != nullptr) this->store_->load("band_counts", this->band_counts_raw_);
  if (this->store_ != nullptr) {
    std::string usage;
    JsonDocument usage_doc;
    if (this->store_->load("co2_uso", usage) && !deserializeJson(usage_doc, usage))
      this->room_.co2_usage().read(usage_doc.as<JsonObjectConst>());
  }
  this->load_clock_();
  this->load_shortcut_();
  this->load_manuals_();
  this->load_views_();
  this->load_notes_();
  if (this->store_ != nullptr) {
    // Un error de lectura tampoco confirma que el almacén esté vacío: no es instalación nueva.
    bool fresh = true;
    bool settings_seen = false;  // hay ajustes guardados (sueltos o en el respaldo), se lean o no
    const auto load_config = [this, &fresh, &settings_seen](const std::string &section, std::string &data) {
      const auto status = this->store_->read_status(section, data);
      if (status != StoreRead::ABSENT) fresh = false;
      if (status == StoreRead::READ_FAILED) {
        this->unread_.insert(section);
        this->report_config_(section, "no se pudo leer del disco: no se carga ni se pisa; reiniciar el master");
      }
      if (status != StoreRead::ABSENT && (section == "settings" || section == "config")) settings_seen = true;
      return status == StoreRead::FOUND;
    };
    std::string bundle;
    if (load_config("config", bundle)) {
      // Con un blob guardado, las ediciones siguientes van al blob completo. Si no, un blob ilegible
      // taparía cada reinicio.
      this->bundle_store_ = true;
      JsonDocument doc;
      if (deserializeJson(doc, bundle) || !doc.is<JsonObjectConst>()) {
        this->report_config_("config", "el respaldo guardado no se puede leer; arranca con la config de fábrica");
      } else if ((doc["version"] | 1) > kConfigFormat) {
        this->store_newer_ = true;
        this->report_config_("config", formato_mas_nuevo("la config guardada", doc["version"] | 1) + kNoSePisa);
      } else {
        const JsonObjectConst root = doc.as<JsonObjectConst>();
        const ApiResponse restored = this->restore_(root, false);
        if (restored.status == 200) {
          this->settings_read_ = true;
          this->check_controller_clashes_();  // restore_ no revisa pares: el arranque sí
          this->check_rule_references_();
          restore_light_level(this->room_, root["config"]["phases"].as<JsonObjectConst>());
          this->light_level_until_saved_ = this->room_.phase_light_override_until();
          this->restore_time_rules_();
          return;
        }
        // El respaldo no cierra entero; se carga sección por sección lo que sirve.
        JsonDocument why;
        deserializeJson(why, restored.body);
        this->report_config_("config", std::string(why["error"] | "no cierra") + "; se carga lo que sirve");
        for (const char *section : kSections) {
          if ((std::string(section) == "tasks" || std::string(section) == "shortcuts") && root["config"][section].isUnbound()) continue;
          this->load_section_(section, root["config"][section].as<JsonObjectConst>());
        }
      }
      this->factory_password_if_unread_(settings_seen);
      this->migrate_factory_room_();
      // Arranque: la sala ya cargó en el bucle; el riego de las reglas se descarta antes de aplicar.
      for (const std::string &aviso : quitar_riego(this->rules_, riego_outputs(this->registry_, this->room_settings_.id)))
        this->report_config_("rules", aviso);
      this->check_rule_references_();
      this->migrate_leaf_offset_();
      this->apply_room_config_();
      this->restore_time_rules_();
      return;
    }
    std::string stamp;
    JsonDocument formato;
    if (load_config("formato", stamp) && !deserializeJson(formato, stamp) && (formato["version"] | 1) > kConfigFormat) {
      this->store_newer_ = true;
      this->report_config_("config", formato_mas_nuevo("la config guardada", formato["version"] | 1) + kNoSePisa);
    }
    for (const char *section : kSections) {
      std::string data;
      if (this->store_newer_ || !load_config(section, data) || data.empty())
        continue;
      JsonDocument doc;
      if (deserializeJson(doc, data) || !doc.is<JsonObjectConst>()) {
        this->report_config_(section, "no se puede leer; queda la config de fábrica");
        continue;
      }
      this->load_section_(section, doc.as<JsonObjectConst>());
    }
    // Instalación nueva: la contraseña de fábrica queda activa y guardada, así un reinicio no la vuelve a elegir.
    if (fresh) {
      this->settings_.web_password_enabled = true;
      this->settings_.web_password = kFactoryWebPassword;
      this->settings_.temp_high_c = kFactoryTempHighC;
      this->settings_.temp_low_c = kFactoryTempLowC;
      if (!this->save_("settings"))
        this->report_config_("settings", "no se pudo guardar la contraseña de fábrica");
    }
    this->factory_password_if_unread_(settings_seen);
  }
  this->migrate_factory_room_();
  // Arranque: la sala ya cargó en el bucle; el riego de las reglas se descarta antes de aplicar.
  for (const std::string &aviso : quitar_riego(this->rules_, riego_outputs(this->registry_, this->room_settings_.id)))
    this->report_config_("rules", aviso);
  this->check_rule_references_();
  this->migrate_leaf_offset_();
  this->apply_room_config_();
  this->restore_time_rules_();
}

// Ajustes guardados que no se pudieron leer no apagan la contraseña: rige la de fábrica, sólo en memoria,
// así no se pisa lo guardado. La página de entrada la muestra.
void Master::factory_password_if_unread_(bool settings_seen) {
  if (!settings_seen || this->settings_read_) return;
  this->settings_.web_password_enabled = true;
  this->settings_.web_password = kFactoryWebPassword;
  this->report_config_("settings", std::string("ajustes sin leer; rige la contraseña de fábrica") +
                                       (this->unread_.empty() ? " hasta guardar los ajustes" : ""));
}

void Master::load_section_(const std::string &section, JsonObjectConst root) {
  std::string error;    // lo que no deja entrar a la sección entera
  std::string skipped;  // ítems sueltos que no pasaron; el resto de la sección entra
  if (section == "devices") {
    std::vector<Device> devices;
    if (read_devices(root, devices, error, &this->unknown_devices_)) {
      this->registry_.replace_all(devices);
      this->registry_.set_decommissioned(read_decommissioned(root));
      this->registry_.set_archived_outputs(read_archived_outputs(root));
    }
  } else if (section == "phases") {
    JsonDocument kept;
    keep_valid_phases(root, kept, skipped);
    PhaseTable phases;
    bool loaded = read_phases(kept.as<JsonObjectConst>(), phases, error);
    if (!loaded && !kept["cycle"].isUnbound()) {
      // Un historial corrupto no descarta fases válidas. Sólo se atribuye el error al
      // historial si la misma tabla se puede cargar al quitarlo.
      const std::string cycle_error = error;
      kept.remove("cycle");
      error.clear();
      loaded = read_phases(kept.as<JsonObjectConst>(), phases, error);
      if (loaded) skipped += "historial de fases descartado: " + cycle_error + "; ";
    }
    if (loaded) {
      this->room_.set_phases(phases);
      restore_light_level(this->room_, root);
      this->light_level_until_saved_ = this->room_.phase_light_override_until();
    }
  } else if (section == "controllers") {
    // Un pulso de CO2 mayor que kPulsoCo2MaxS se recorta a ése en la copia que se carga, y el aviso va a
    // config_errors. read_controllers sigue rechazándolo al guardar.
    JsonDocument work;
    work.set(root);
    if (work["controllers"].is<JsonArray>()) {
      for (JsonObject c : work["controllers"].as<JsonArray>()) {
        if (c["variable"] != "co2" || !c["pulse_s"].is<float>() || c["pulse_s"].is<bool>() ||
            c["pulse_s"].as<float>() <= kPulsoCo2MaxS)
          continue;
        c["pulse_s"] = kPulsoCo2MaxS;
        const std::string tope = std::to_string(static_cast<int>(kPulsoCo2MaxS)) + " s";
        this->report_config_(section, "controlador " + std::string(c["id"] | "") + ": el pulso de CO2 pasa de " + tope + "; se recorta a " + tope);
      }
    }
    JsonDocument kept;
    keep_valid_items(work.as<JsonObjectConst>(), "controllers", [](JsonObjectConst r, std::string &e) {
      std::vector<ControllerConfig> one;
      return read_controllers(r, one, e);
    }, kept, skipped);
    // El par que se pisa se carga igual y su aviso va a config_errors.
    if (read_controllers(kept.as<JsonObjectConst>(), this->controllers_, error))
      this->check_controller_clashes_();
  } else if (section == "virtuals") {
    JsonDocument kept;
    keep_valid_items(root, "virtuals", [](JsonObjectConst r, std::string &e) {
      std::vector<VirtualSensor> one;
      return read_virtuals(r, one, e);
    }, kept, skipped);
    read_virtuals(kept.as<JsonObjectConst>(), this->virtuals_, error);
  } else if (section == "rules") {
    for (const std::string &id : rules_with_irrigate(root))
      this->report_config_(section, "regla " + id + ": se quitó la acción regar; el riego se programa en Riego");
    JsonDocument kept;
    keep_valid_items(root, "rules", [](JsonObjectConst r, std::string &e) {
      std::vector<Rule> one;
      return read_rules(r, one, e);
    }, kept, skipped);
    read_rules(kept.as<JsonObjectConst>(), this->rules_, error);
    this->factory_rules_ = root["factory_defaults"] | false;
  } else if (section == "shortcuts") {
    read_shortcuts(root, this->shortcuts_, error);
  } else if (section == "tasks") {
    std::vector<SavedTask> tasks;
    if (read_saved_tasks(root["tasks"], tasks, error)) this->tasks_ = std::move(tasks);
  } else if (section == "room") {
    read_room_settings(root, this->room_settings_, error);
    this->room_leaf_offset_read_ = !root["leaf_offset"].isNull();
  } else if (section == "settings") {
    if (read_master_settings(root, this->settings_, error)) this->settings_read_ = true;
  }
  this->report_config_(section, skipped + error);
}

void Master::report_config_(const std::string &section, const std::string &message) {
  if (message.empty()) return;
  std::string text = message;
  if (text.size() >= 2 && text.compare(text.size() - 2, 2, "; ") == 0) text.resize(text.size() - 2);
  this->config_errors_.push_back(section + ": " + text);
}

void Master::check_controller_clashes_() {
  const std::string clash = controllers_clash(this->controllers_, this->room_.phases().phases());
  if (!clash.empty()) this->report_config_("controllers", clash);
  for (const auto &c : this->controllers_) {
    if (c.enabled && c.source.points.empty())
      this->report_config_("controllers", "controlador " + c.id + ": elegir una fuente de medición; sin fuente no controla");
  }
}

void Master::check_rule_references_() {
  if (this->factory_rules_) return;
  for (const std::string &aviso :
       rule_problems(this->rules_, this->controllers_, this->room_.phases(),
           configuration_catalog(this->registry_, this->gateway_, this->virtuals_, this->room_settings_.id)))
    this->report_config_("rules", aviso);
}

std::set<std::string> Master::confirmed_outputs_() const {
  std::set<std::string> outputs;
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED)
      continue;
    for (const auto &link : device.links) {
      bool climate = false;
      if (this->gateway_.output_link(device, link, climate)) outputs.insert(link.key);
    }
  }
  return outputs;
}

bool detail::validate_room_update(JsonObjectConst request, const RoomSettings &current, RoomSettings &next,
                                   std::string &error) {
  // Los programas propios comparten el caudal general: validar siempre el conjunto resultante,
  // también si /room sólo actualiza las fases o la calibración del programa general.
  JsonDocument merged;
  merged.set(request);
  JsonDocument programs;
  deserializeJson(programs, write_program_configuration(current.programs, current.prime_s,
                                                        current.programs_by_phase, current.phase_programs));
  if (request["programs"].isUnbound() || request["programs"].isNull()) merged["programs"] = programs["zones"];
  if (request["programs_by_phase"].isUnbound()) merged["programs_by_phase"] = current.programs_by_phase;
  if (request["phase_programs"].isUnbound()) merged["phase_programs"] = programs["phase_programs"];
  if (!read_room_settings(merged.as<JsonObjectConst>(), next, error)) return false;
  if (request["point_names"].isUnbound() || request["point_names"].isNull()) next.point_names = current.point_names;
  if (request["point_slots"].isUnbound() || request["point_slots"].isNull()) next.point_slots = current.point_slots;
  if (request["prime_s"].isUnbound() || request["prime_s"].isNull()) next.prime_s = current.prime_s;
  if (request["pressure_switch"].isUnbound() || request["pressure_switch"].isNull())
    next.pressure_switch = current.pressure_switch;
  if (request["flow_check_s"].isUnbound() || request["flow_check_s"].isNull()) next.flow_check_s = current.flow_check_s;
  if (request["flow_min"].isUnbound() || request["flow_min"].isNull()) next.flow_min = current.flow_min;
  if (request["grace_s"].isUnbound() || request["grace_s"].isNull()) next.grace_s = current.grace_s;
  if (request["leaf_offset"].isUnbound() || request["leaf_offset"].isNull()) next.leaf_offset_c = current.leaf_offset_c;
  if (request["light_power_key"].isUnbound()) next.light_power_key = current.light_power_key;
  if (request["light_power_auto"].isUnbound()) next.light_power_auto = current.light_power_auto;
  // La altura de la lámpara sólo cambia por POST /light/height (con su fecha y su evento), nunca por /room.
  next.lamp_height_cm = current.lamp_height_cm;
  next.lamp_height_at = current.lamp_height_at;
  next.lamp_height_max_cm = current.lamp_height_max_cm;
  if (request["light_maintenance"].isUnbound()) next.light_maintenance = current.light_maintenance;
  next.light_maintenance_until = next.light_maintenance ? current.light_maintenance_until : 0;
  return true;
}

bool detail::validate_settings_update(JsonObjectConst request, const MasterSettings &current, MasterSettings &next,
                                       std::string &error) {
  next = current;
  return read_master_settings(request, next, error, true);
}

void detail::persist_room_update(const RoomSettings &next, RoomSettings &current, DeviceRegistry &devices,
                                 ConfigurationEffects &effects) {
  if (next.id != current.id) {
    bool moved = false;
    for (auto &device : devices.devices_mut()) {
      if (device.room == current.id) {
        device.room = next.id;
        moved = true;
      }
    }
    // Con bundle, esta primera escritura todavía incluye la sala anterior. La segunda intenta
    // guardar la configuración completa nueva incluso si ésta falló: es la política histórica.
    if (moved) effects.persist_devices();
  }
  current = next;
  effects.persist_room();
}

bool detail::persist_settings_update(const MasterSettings &next, MasterSettings &current, ConfigurationEffects &effects) {
  if (next.mqtt_host != current.mqtt_host || next.mqtt_port != current.mqtt_port ||
      next.mqtt_user != current.mqtt_user || next.mqtt_password != current.mqtt_password ||
      next.mqtt_base_topic != current.mqtt_base_topic)
    effects.mqtt_changed();
  current = next;
  return effects.persist_settings();
}

void Master::ConfigurationAdapter::persist_devices() { this->master_.api_save_(this->context_, "devices"); }
void Master::ConfigurationAdapter::persist_room() { this->master_.api_save_(this->context_, "room"); }
bool Master::ConfigurationAdapter::persist_settings() { return this->master_.save_("settings"); }
void Master::ConfigurationAdapter::apply() { this->master_.apply_room_config_(); }
void Master::ConfigurationAdapter::mqtt_changed() {
  ++this->master_.mqtt_generation_;
  this->master_.on_mqtt_status(false, "", this->context_.now_ms);
}

void Master::apply_room_config_() {
  this->refresh_protection_blocks_();
  this->room_.set_alert_timing(this->settings_.alert_repeat_min * 60000U, this->settings_.device_silent_min * 60000U,
                               this->settings_.sensor_no_reading_min * 60000U, this->settings_.signal_max_age_s * 1000U);
  this->room_.set_door_open_ms(this->settings_.door_open_min * 60000U);
  this->room_.alerts().set_fall_window(this->settings_.room_down_min * 60000U);
  this->room_.set_light_night_ms(this->settings_.light_night_min * 60000U);
  this->room_.set_temp_alerts(this->settings_.temp_high_c, this->settings_.temp_low_c);
  this->room_.set_rh_alert(this->settings_.rh_high_pct);
  this->room_.set_lamp_height_alert(this->room_settings_.lamp_height_cm, this->room_settings_.lamp_height_max_cm);
  this->room_.set_duty_high_pct(this->settings_.duty_high_pct);
  this->room_.set_lamp_drop_pct(this->settings_.lamp_drop_pct);
  this->room_.set_relative_alerts(this->settings_.relative_temp_c, this->settings_.relative_rh_pct,
                                  this->settings_.relative_co2_ppm, this->settings_.relative_sustain_min * 60000U);
  this->room_.set_co2_rise_ppm_min(static_cast<float>(this->settings_.co2_rise_ppm_min));
  this->room_.set_co2_max_ppm(static_cast<float>(this->settings_.co2_max_ppm));
  this->room_.set_co2_door_min_ms(this->settings_.co2_door_min * 60000U);
  this->aire_.set_config(this->settings_.aire);
  this->room_.set_point_names(this->room_settings_.point_names);
  this->room_.set_pair_check(this->settings_.pair_diff_temp_c, this->settings_.pair_diff_rh,
                             this->settings_.pair_diff_min * 60000U);
  // Pausas de avisos: el Device guarda la pausa; Alerts la copia en cada aplicación (también al arrancar).
  for (const auto &device : this->registry_.devices())
    this->room_.alerts().set_pause(device.id, device.watch_pause_until);
  // Calefactores que el respaldo de un nodo no va a tratar bien: al historial, una vez por cambio.
  for (const auto &device : this->registry_.devices()) {
    const std::string aviso = aviso_calefactores(device);
    if (!aviso.empty() && std::none_of(this->recent_events_.begin(), this->recent_events_.end(),
                                       [&](const LogRecord &r) { return r.id == device.id && r.value == aviso; }))
      this->event_(device.id, aviso, "respaldo", this->last_wall_, this->last_now_ms_);
  }
  RoomConfig cfg;
  std::map<std::string, SensorSource> sensors;
  cfg.id = this->room_settings_.id;
  cfg.light_mode = this->room_settings_.light_mode;
  cfg.light_thresholds = this->room_settings_.light_thresholds;
  cfg.irrigation.prime_s = this->room_settings_.prime_s;
  cfg.irrigation.pressure_switch = this->room_settings_.pressure_switch;
  cfg.irrigation.flow_check_ms = this->room_settings_.flow_check_s * 1000;
  cfg.irrigation.flow_min = this->room_settings_.flow_min;
  cfg.program_grace_s = this->room_settings_.grace_s;
  cfg.irrigation.signal_max_age_ms = this->settings_.signal_max_age_s * 1000U;
  cfg.programs = this->room_settings_.programs;
  cfg.programs_by_phase = this->room_settings_.programs_by_phase;
  cfg.phase_programs = this->room_settings_.phase_programs;
  cfg.leaf_offset_c = this->room_settings_.leaf_offset_c;
  cfg.light_maintenance = this->room_settings_.light_maintenance;
  std::string rule_lamps;
  for (const auto &rule : this->rules_) {
    if (rule.id != "lamparas-antes-del-dia" || !rule.enabled) continue;
    cfg.light_power_blocked = true;
    for (const auto &a : rule.actions)
      if (a.kind == ActionKind::SWITCH && a.on && !a.output.empty() && rule_lamps.empty()) rule_lamps = a.output;
  }
  if (!this->room_settings_.light_power_key.empty()) cfg.light_power_key = this->room_settings_.light_power_key;
  else if (this->room_settings_.light_power_auto) cfg.light_power_key = this->light_power_auto_key_(cfg.id);
  // Lo que alimenta las lámparas, para reponerlo si su nodo se reinicia (arrancan OFF): con la regla «Lámparas antes
  // del día» activa, su salida (la luz no maneja la alimentación); si no, la clave elegida o el grupo en Automática.
  if (!rule_lamps.empty()) cfg.light_lamps_key = rule_lamps;
  else if (!cfg.light_power_key.empty()) cfg.light_lamps_key = cfg.light_power_key;
  else if (this->room_settings_.light_power_auto) cfg.light_lamps_key = this->lamps_group_key_(cfg.id);
  cfg.light_power_watched = this->light_sensor_linked_(cfg.id);
  for (const auto &kv : this->registry_.roles(cfg.id))
    cfg.roles[kv.first] = kv.second;
  std::map<std::string, std::string> device_names, link_names, point_labels;
  std::map<std::string, size_t> unnamed_roles, output_names;
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED) continue;
    for (const auto &link : device.links) {
      bool climate = false;
      if (link.label.empty() && !link.role.empty() && link.role != "otro" && this->gateway_.output_link(device, link, climate))
        ++unnamed_roles[link.role];
    }
  }
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED) continue;
    device_names[device.id] = cp::display_name(device);
    for (const auto &link : device.links) {
      if (!link.label.empty()) link_names[link.key] = link.label;
      bool climate = false;
      if (!this->gateway_.output_link(device, link, climate)) continue;
      const auto slash = link.entity.find('/');
      const std::string entity = slash == std::string::npos ? link.entity : link.entity.substr(slash + 1);
      std::string name = link.label;
      if (name.empty()) {
        name = link.role.empty() || link.role == "otro" ? entity : output_role_name(link.role);
        if (unnamed_roles[link.role] > 1) name += " · " + entity;
      }
      link_names[link.key] = name;
      ++output_names[name];
    }
  }
  // Sólo presentación; no se modifica ningún enlace, clave, causa estructurada ni registro histórico.
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED) continue;
    for (const auto &link : device.links) {
      bool climate = false;
      if (link.role != "otro" && this->gateway_.output_link(device, link, climate) && output_names[link_names[link.key]] > 1)
        link_names[link.key] += " (" + device_names[device.id] + ")";
    }
  }
  this->room_.alerts().set_names(device_names, link_names);
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED)
      continue;
    this->room_.alerts().watch_device(device.id, this->last_now_ms_);
    std::set<std::string> measurement_points, climate_points;
    for (const auto &link : device.links) {
      // apagar_sin_dueno=false no aplica a la valvula de CO2 ni al riego (bomba y zonas): si quedan ON sin dueño, se
      // apagan. Un gas abierto o un riego prendido sin límite no son un estado que se conserve.
      const bool valvula_co2 = link.role == "co2_valvula" || link.role == "co2";
      const bool riego = link.role == "bomba" || (link.role.size() > 4 && link.role.compare(0, 4, "zona") == 0);
      if (!link.no_use && !link.apagar_sin_dueno && !valvula_co2 && !riego) cfg.sin_apagado_sin_dueno.insert(link.key);
      bool climate = false;
      if (this->gateway_.output_link(device, link, climate)) {
        if (!link_available(device, link)) {
          cfg.unavailable_outputs.insert(link.key);
          if (!link_present(device, link)) continue;
        }
        cfg.output_sources[link.key] = RoomConfig::OutputSource{device.id, link.entity};
        if (dimmable_light(device, link, cfg.id)) cfg.dimmable_outputs.insert(link.key);
        if (!link.dimmable) cfg.on_off_lights.insert(link.key);
      }
      else {
        std::string name;
        if (device.driver == DriverKind::ESPHOME) {
          const bool sensor = link.entity.compare(0, 7, "sensor/") == 0;
          const bool binary = link.entity.compare(0, 14, "binary_sensor/") == 0;
          const bool legacy = link.entity.compare(0, 7, "sensor-") == 0 ||
                              link.entity.compare(0, 14, "binary_sensor-") == 0;
          if (!sensor && !binary && !legacy) continue;
          if (sensor || binary) name = link.entity.substr(sensor ? 7 : 14);
        }
        if (device.driver == DriverKind::TASMOTA) {
          const std::string field = link.entity.substr(link.entity.find_last_of('.') + 1);
          if (field == "Temperature") name = "Temperatura";
          if (field == "Humidity") name = "Humedad";
        } else if (device.driver == DriverKind::SHELLY) {
          const std::string field = link.entity.substr(link.entity.find_last_of('/') + 1);
          if (field == "apower") name = "Potencia";
          if (field == "energy") name = "Energía";
        }
        if (!link.label.empty()) name = link.label;
        sensors[link.key] = SensorSource{device.id, link.entity, name};
        if (link.offset != 0.0f) cfg.sensor_offsets[link.key] = link.offset;
        std::string point;
        Variable variable;
        if (split_signal_key(link.key, point, variable)) {
          measurement_points.insert(point);
          if (variable == Variable::TEMP || variable == Variable::RH) climate_points.insert(point);
        }
      }
    }
    if (device.room == cfg.id && !device.label.empty()) {
      // El Clima puede tener lux y CO₂ además de un solo punto de temperatura/humedad.
      if (measurement_points.count(device.id)) point_labels[device.id] = device.label;
      else if (measurement_points.count(device.id + "/clima")) point_labels[device.id + "/clima"] = device.label;
      else if (measurement_points.size() == 1) point_labels[*measurement_points.begin()] = device.label;
      else if (climate_points.size() == 1) point_labels[*climate_points.begin()] = device.label;
    }
  }
  for (const auto &sensor : this->virtuals_)
    if (!sensor.name.empty()) point_labels[sensor.id] = sensor.name;
  this->room_.set_point_labels(std::move(point_labels));
  this->room_.configure_sensors(sensors, this->last_now_ms_);

  const auto first_of = [&cfg](const char *role) {
    const auto it = cfg.roles.find(role);
    return it == cfg.roles.end() || it->second.empty() ? std::string() : it->second.front();
  };
  cfg.irrigation.pump = first_of(kRolePump);
  cfg.irrigation.flow_key = first_of(kRoleFlow);
  cfg.light_sensor_key = first_of(kRoleLightSensor);
  for (int zone = kProgramZones; zone >= 1; zone--) {
    const std::string valve = first_of(("zona" + std::to_string(zone)).c_str());
    if (!valve.empty() && cfg.irrigation.zone_valves.empty())
      cfg.irrigation.zone_valves.assign(static_cast<size_t>(zone), "");
    if (!cfg.irrigation.zone_valves.empty())
      cfg.irrigation.zone_valves[static_cast<size_t>(zone - 1)] = valve;
  }

  cfg.controllers = this->controllers_;
  cfg.virtuals = this->virtuals_;
  // Una fuente vacía conserva la configuración pero no gobierna: no se elige ni mezcla un sensor implícitamente.
  cfg.rules = this->rules_;
  // El motor tampoco puede habilitar una regla rota desde otra regla. Se conservan las definiciones
  // guardadas y su enabled en la API; sólo la copia de ejecución queda desarmada hasta repararla.
  const auto catalog = configuration_catalog(this->registry_, this->gateway_, this->virtuals_, cfg.id);
  cfg.output_groups = catalog.output_groups;
  for (auto &rule : cfg.rules) {
    if (!rule.review && rule_problems(this->rules_, this->controllers_, this->room_.phases(), catalog, rule.id).empty())
      continue;
    cfg.unavailable_rules.insert(rule.id);
    rule.enabled = false;
  }
  if (this->factory_rules_) {
    // Fábrica espera sus dependencias; cada alta/baja vuelve a aplicar la config.
    cfg.rules.erase(std::remove_if(cfg.rules.begin(), cfg.rules.end(), [&](const Rule &rule) {
      return cfg.unavailable_rules.count(rule.id) != 0;
    }), cfg.rules.end());
  }
  if (this->datalog_ != nullptr) this->datalog_->set_room(cfg.id);
  this->room_.configure(cfg);
  this->room_.set_stagger(this->settings_.stagger_on_s);
  this->review_inventory_alerts_();
  this->review_valve_contact_();
  this->room_.set_light_maintenance(cfg.light_maintenance);
  if (this->shortcut_levels_loaded_) {
    this->room_.restore_normal_levels(this->shortcut_normal_levels_);
    this->shortcut_levels_loaded_ = false;
  }
  this->update_shortcut_(this->last_wall_, this->last_now_ms_);
  if (this->audit_config_.empty()) this->audit_config_ = this->backup_json_();
}

bool Master::co2_sensor_linked_(const std::string &device_id, const std::vector<EntityLink> &links) const {
  return detail::co2_sensor_linked(this->registry_, this->gateway_, device_id, links);
}

// Lo que no se pudo leer sigue en el disco: guardar encima lo perdería. Sin saber qué dice el respaldo o el formato, nada.
bool Master::save_blocked_(const std::string &section, bool bundle) const {
  if (this->store_newer_) return true;  // pisaría lo que dejó un master más nuevo
  return bundle ? !this->unread_.empty()
                : this->unread_.count(section) != 0 || this->unread_.count("config") != 0 || this->unread_.count("formato") != 0;
}

std::string Master::save_error_(const std::string &section) const {
  if (this->store_newer_) return std::string("la config guardada es de una versión más nueva de Canopilot") + kNoSePisa;
  if (!this->unread_.empty()) return "la config guardada no se pudo leer al arrancar y no se pisa: reiniciar el master";
  return "no se pudo guardar " + section;
}

bool Master::save_(const std::string &section) {
  if (this->store_ == nullptr)
    return true;
  return this->persist_config_(section, this->backup_json_(), this->bundle_store_);
}

bool Master::persist_config_(const std::string &section, const std::string &after, bool bundle) {
  if (this->store_ == nullptr) return true;
  if (this->save_blocked_(section, bundle)) return false;
  const auto before = this->audit_config_;
  const int override_pct = this->room_.phase_light_override();
  const int64_t override_until = this->room_.phase_light_override_until();
  const auto put_override = [&](JsonObject phases) {
    phases["phase_override_pct"] = override_pct;
    if (override_until > 0) phases["phase_override_until"] = override_until;
  };
  // La intención temporal viaja con la fase activa en el mismo guardado local.
  // Queda fuera de los respaldos descargables y del historial de ajustes.
  if (bundle) {
    std::string stored = after;
    if (override_pct >= 1) {
      JsonDocument local;
      if (deserializeJson(local, after)) return false;
      put_override(local["config"]["phases"].as<JsonObject>());
      stored = to_json(local);
    }
    if (!this->store_->save("config", stored)) return false;
    this->bundle_store_ = true;
    this->audit_config_ = after;
  } else {
    JsonDocument saved, current, section_doc;
    deserializeJson(saved, before); deserializeJson(current, after);
    section_doc.set(current["config"][section]);
    if (section == "phases" && override_pct >= 1) put_override(section_doc.as<JsonObject>());
    if (!this->store_->save(section, to_json(section_doc))) return false;
    saved["config"][section] = current["config"][section];
    this->audit_config_ = to_json(saved);
  }
  if (bundle || section == "phases") this->light_level_until_saved_ = override_until;
  ++this->config_saves_;
  if (!this->api_saving_) this->config_event_(before, this->audit_config_, "master", "", this->last_wall_, this->last_now_ms_);
  return true;
}

void Master::migrate_leaf_offset_() {
  if (this->room_leaf_offset_read_) return;
  this->room_leaf_offset_read_ = true;
  for (const auto &c : this->controllers_) {
    if (c.variable != Variable::VPD || !c.enabled) continue;
    const float offset = c.leaf_offset_c;
    if (std::isfinite(offset) && offset != 0.0f && std::fabs(offset) <= kMaxLeafOffsetC) {
      this->room_settings_.leaf_offset_c = offset;
      this->leaf_offset_save_pending_ = true;
      char text[96];
      snprintf(text, sizeof(text), "el offset de hoja pasa a la sala: %.1f °C, del controlador %s", offset, c.id.c_str());
      this->report_config_("room", text);
    }
    return;
  }
}

void Master::migrate_factory_room_() {
  static constexpr char kOldFactoryRoomId[] = "cuarto";
  if (this->room_settings_.id == kOldFactoryRoomId) {
    this->room_settings_.id = kFactoryRoomId;
    this->factory_room_save_pending_ = true;
  }
  // También los equipos de una sala de fábrica que nunca se guardó: arranca con el id nuevo y ellos tienen el viejo.
  if (this->room_settings_.id != kFactoryRoomId) return;
  for (auto &device : this->registry_.devices_mut()) {
    if (device.room != kOldFactoryRoomId) continue;
    device.room = kFactoryRoomId;
    this->factory_room_save_pending_ = true;
  }
}

std::string Master::backup_json_() const {
  return write_backup({this->registry_, this->unknown_devices_, this->room_.phases(), this->controllers_,
                       this->virtuals_, this->rules_, this->factory_rules_, this->tasks_, this->shortcuts_,
                       this->room_settings_, this->settings_});
}

ApiResponse Master::restore_(JsonObjectConst root, bool persist, const WallTime &wall, uint32_t now_ms) {
  PreparedRestore next;
  const auto prepared = prepare_restore(root, next);
  if (prepared.status != 200) return this->error_(prepared.status, prepared.error);
  if (persist) {
    std::string stored;
    if (root["config"]["phases"]["phase_override_pct"].isUnbound() &&
        root["config"]["phases"]["phase_override_until"].isUnbound()) {
      stored = to_json(root);
    } else {
      JsonDocument imported;
      imported.set(root);
      imported["config"]["phases"].as<JsonObject>().remove("phase_override_pct");
      imported["config"]["phases"].as<JsonObject>().remove("phase_override_until");
      stored = to_json(imported);
    }
    if (this->store_ == nullptr || !this->store_->save("config", stored))
      return this->error_(503, "no se pudo guardar el respaldo");
  }
  if (persist) {
    this->outbox_.clear();
    this->delivery_.discard_queued();
    this->zigbee_.clear_outbox();
    this->discard_saved_manuals_();
    for (const auto &d : this->registry_.devices()) for (const auto &l : d.links) {
      bool climate = false;
      if (!this->gateway_.output_link(d, l, climate)) continue;
      Command off; off.output = l.key; off.on = false; off.cause = "restaurar configuración";
      std::string reason;
      if (this->io_adapter_.send(off, reason)) {
        LogRecord r; r.kind = LogKind::ACTION; r.id = l.key; r.value = "off"; r.cause = off.cause;
        r.time_valid = wall.valid; r.epoch_s = wall.epoch_s; r.day = wall.day; r.sec_of_day = wall.sec_of_day; r.ms = now_ms;
        this->log_adapter_.append(r);
      }
    }
  }
  // Restaurar compara la misma entidad física, aunque cambie la clave. Una entidad nueva parte de protección activa.
  std::vector<std::pair<std::string, bool>> protection_changes;
  if (persist) for (const auto &device : next.devices) {
    const Device *previous = this->registry_.find(device.id);
    for (const auto &link : device.links) {
      if (!role_is_compressor(link.role)) continue;
      bool was_protected = true;
      if (previous != nullptr) {
        const auto old = std::find_if(previous->links.begin(), previous->links.end(),
                                     [&](const EntityLink &before) { return before.entity == link.entity; });
        if (old != previous->links.end()) was_protected = old->protection;
      }
      if (was_protected != link.protection) protection_changes.emplace_back(link.key, link.protection);
    }
  }
  this->protection_writes_.clear();
  this->registry_.replace_all(std::move(next.devices));
  this->registry_.set_decommissioned(std::move(next.decommissioned));
  this->registry_.set_archived_outputs(std::move(next.archived_outputs));
  this->unknown_devices_.clear();
  this->gateway_ = DeviceGateway(&this->registry_);
  // Gateway y equipos nuevos no saben lo que mostró cada nodo (consigna y protocolo del aire, ajustes, estados): sin el
  // volcado inicial, el aire quedaba «sin aire» hasta un reinicio. Los hosts reabren los streams, como al arrancar.
  ++this->streams_generation_;
  std::map<std::string, float> normal_levels;
  // Restaurar un respaldo no traslada el brillo normal a otra entidad que reutilice la clave.
  for (const auto &entry : this->room_.normal_levels()) {
    const auto old = this->room_.config().output_sources.find(entry.first);
    if (old == this->room_.config().output_sources.end()) continue;
    for (const auto &device : this->registry_.devices()) for (const auto &link : device.links)
      if (dimmable_light(device, link, next.room.id) && link.key == entry.first &&
          device.id == old->second.device && link.entity == old->second.entity)
        normal_levels.insert(entry);
  }
  // El historial de avisos es de la sala, no de la configuración: restaurar no lo borra (sí lo activo, como al arrancar).
  const std::deque<Alerts::Event> &old_history = this->room_.alerts().history();
  const std::vector<Alerts::Event> history(old_history.begin(), old_history.end());
  this->room_ = Room(&this->io_adapter_, &this->notify_adapter_, &this->log_adapter_);
  this->light_level_until_saved_ = 0;
  this->room_.alerts().restore_history(history);
  this->bind_alert_history_();
  this->room_.restore_normal_levels(normal_levels);
  this->room_.set_phases(next.phases, wall, now_ms);
  // Import: read_rules salta la acción regar y el riego de reglas se descarta; ambos avisos van a config_errors.
  for (const std::string &id : next.irrigate_rules)
    this->report_config_("rules", "regla " + id + ": se quitó la acción regar; el riego se programa en Riego");
  for (const std::string &aviso : quitar_riego(next.rules, riego_outputs(this->registry_, next.room.id)))
    this->report_config_("rules", aviso);
  this->controllers_ = std::move(next.controllers); this->virtuals_ = std::move(next.virtuals); this->rules_ = std::move(next.rules);
  this->factory_rules_ = next.factory_rules;
  this->tasks_ = std::move(next.tasks);
  this->shortcuts_ = std::move(next.shortcuts);
  if (next.settings.mqtt_host != this->settings_.mqtt_host || next.settings.mqtt_port != this->settings_.mqtt_port ||
      next.settings.mqtt_user != this->settings_.mqtt_user || next.settings.mqtt_password != this->settings_.mqtt_password ||
      next.settings.mqtt_base_topic != this->settings_.mqtt_base_topic) {
    ++this->mqtt_generation_;
    this->on_mqtt_status(false, "", now_ms);
  }
  this->room_settings_ = next.room; this->settings_ = next.settings;
  this->migrate_factory_room_();
  this->room_leaf_offset_read_ = next.leaf_offset_present;
  this->migrate_leaf_offset_();
  this->action_on_.clear(); this->bundle_store_ = true;
  if (persist) {  // el respaldo de esta versión ya reemplazó al más nuevo y a lo que no se pudo leer
    this->store_newer_ = false;
    this->unread_.clear();
  }
  this->apply_room_config_();
  if (persist) { this->audit_config_ = this->backup_json_(); ++this->config_saves_; }
  // Guardado no es contacto: la revisión queda pendiente para todos los navegadores hasta «Listo».
  if (persist) this->set_review_("restore", "", wall);
  for (const auto &change : protection_changes)
    this->event_(change.first, change.second ? "protección del compresor activada" : "protección del compresor desactivada",
                 "equipos", wall, now_ms);
  return ApiResponse{200, "{\"ok\":true}"};
}

void Master::step_phase_plan_(const WallTime &wall, uint32_t now_ms) {
  auto &phases = this->room_.phases();
  auto &alerts = this->room_.alerts();
  alerts.set_time(wall);
  const std::string key = "fase-vencida";
  bool expired_without_next = false, changed = false;
  // Un plan válido es finito. El tope también protege el tick si una tabla se armó por otra vía.
  for (size_t step = 0; phases.automatic() && wall.valid && phases.scheduled_name().empty() && step < phases.phases().size(); ++step) {
    const Phase active = phases.active();
    int32_t start = 0, last_date = 0;
    if (active.duration_days <= 0 || !parse_phase_date(active.started_on, start)) break;
    parse_phase_date("9999-12-31", last_date);
    const int64_t due = static_cast<int64_t>(start) + active.duration_days;
    if (due > last_date) break;  // ni wrap de enteros ni fechas fuera del formato persistido
    const Phase *target = active.next.empty() ? nullptr : phases.find(active.next);
    const int32_t minute = scheduled_minute("", target != nullptr ? target->lights_on_minute : active.lights_on_minute);
    if (wall.day < due || (wall.day == due && wall.sec_of_day / 60 < minute)) break;
    if (target == nullptr) {
      expired_without_next = active.next.empty();
      break;
    }
    Phase next = *target;
    next.started_on = phase_date(static_cast<int32_t>(due));
    clear_phase_anchors(next);
    phases.upsert(next);
    this->room_.set_phase(next.name, wall, now_ms, "plan");
    record_pass(phases, active.name, next);
    changed = true;
  }
  if (changed) this->save_("phases");
  const std::string ref = "fases\n" + phases.active().name + "\nnext";
  const auto old = alerts.active().find(key);
  if (old != alerts.active().end() && old->second.ref != ref) alerts.clear(key, now_ms);
  if (expired_without_next)
    alerts.raise(key, "La fase " + phases.active().name + " terminó su duración y no tiene fase siguiente", now_ms, ref);
  else
    alerts.clear(key, now_ms);
}

// Las filas que el disco o la SD no aceptan esperan en memoria. Avisa al minuto: un CSV abierto un rato en otro
// programa no es una falla. Una fila perdida no espera: con la cola vacía el aviso queda una hora.
void Master::step_log_unsaved_(uint32_t now_ms) {
  if (this->datalog_ == nullptr) return;
  constexpr const char *key = "historial-sin-guardar";
  constexpr uint32_t kLostShowMs = 3600000;
  Alerts &alerts = this->room_.alerts();
  const DataLog::Unsaved unsaved = this->datalog_->unsaved();
  const size_t lost = unsaved.lost - this->log_lost_before_;
  const auto rows = [](size_t n) { return std::to_string(n) + (n == 1 ? " fila" : " filas"); };
  const std::string where = std::string(this->datalog_->storage_kind()) == "sd" ? "la tarjeta SD" : "el disco";
  const std::string lost_text = lost == 0 ? "" : "; se " + std::string(lost == 1 ? "perdió " : "perdieron ") + rows(lost);
  if (unsaved.pending == 0) {
    const bool emptied = this->log_unsaved_ms_ && alerts.active().count(key) != 0;
    this->log_unsaved_ms_.reset();
    if (emptied) {
      alerts.recover(key, now_ms, "El historial se volvió a guardar" + lost_text);
    } else if (lost > 0) {
      if (!this->log_lost_ms_) this->log_lost_ms_ = now_ms;
      if (ms_since(*this->log_lost_ms_, now_ms) < kLostShowMs) {
        alerts.raise(key,
                     (lost == 1 ? "Se perdió " : "Se perdieron ") + rows(lost) + " del historial: " + where +
                         (lost == 1 ? " no la aceptó y no entró en la memoria" : " no las aceptó y no entraron en la memoria"),
                     now_ms, "ajustes\nhistorial");
        return;
      }
      alerts.clear(key, now_ms);
    }
    this->log_lost_ms_.reset();
    this->log_lost_before_ = unsaved.lost;
    return;
  }
  if (!this->log_unsaved_ms_) this->log_unsaved_ms_ = now_ms;
  if (ms_since(*this->log_unsaved_ms_, now_ms) < 60000U) return;
  alerts.raise(key,
               "El historial no se puede guardar en " + where + ": " + rows(unsaved.pending) + " en memoria" + lost_text,
               now_ms, "ajustes\nhistorial");
}

void Master::tick(const WallTime &wall_in, uint32_t now_ms) {
  const WallTime wall = this->effective_wall_(wall_in, now_ms);
  this->last_wall_ = wall; this->last_now_ms_ = now_ms;
  this->review_probes_(now_ms);
  this->name_discovered_();
  if (this->room_settings_.light_maintenance_until > 0 && wall.valid &&
      wall.epoch_s >= this->room_settings_.light_maintenance_until)
    this->set_light_maintenance_(false, 0);
  if (this->leaf_offset_save_pending_) {
    this->leaf_offset_save_pending_ = false;
    this->save_("room");
  }
  if (this->factory_room_save_pending_) {
    this->factory_room_save_pending_ = false;
    this->save_("devices");
    this->save_("room");
  }
  // Z2M publica availability cuando cambia, no cada tick. Mantiene vida, nunca frescura de lecturas.
  this->zigbee_.refresh_presence(now_ms);
  this->update_shortcut_(wall, now_ms);
  this->restore_manuals_(wall, now_ms);
  int32_t scheduled_day = 0;
  auto &phases = this->room_.phases();
  // Llega el día programado a su minuto (o al encendido de la fase nueva si no tiene hora); un día más tarde, ya.
  const Phase *scheduled_phase = phases.find(phases.scheduled_name());
  if (phases.automatic() && wall.valid && scheduled_phase != nullptr && parse_phase_date(phases.scheduled_on(), scheduled_day) &&
      (wall.day > scheduled_day || (wall.day == scheduled_day &&
        wall.sec_of_day / 60 >= scheduled_minute(phases.scheduled_at(), scheduled_phase->lights_on_minute)))) {
    Phase p = *scheduled_phase;
    const std::string previous = phases.active().name;
    p.started_on = phases.scheduled_on();
    clear_phase_anchors(p);
    phases.upsert(p);
    this->room_.set_phase(p.name, wall, now_ms);
    record_pass(phases, previous, p);
    phases.cancel_schedule();
    this->save_("phases");
  }
  this->step_phase_plan_(wall, now_ms);
  // Una vez por arranque, con la primera hora válida: tools/informe_prueba.py cuenta así los reinicios y lo caído.
  if (wall.valid && !this->history_restored_) this->restore_after_boot_(wall);
  if (wall.valid && !this->boot_logged_) {
    this->boot_logged_ = true;
    this->event_("master", "arranque", CP_VERSION, wall, now_ms);
  }
  const LightAdvance advance = this->light_advance_();
  this->room_.set_light_advance(advance.has_seconds, advance.seconds);
  this->room_.set_light_ramp_s(rampa_luces_s(this->gateway_, this->room_.config()));
  this->apply_aire_forced_off_(now_ms);
  this->refresh_aire_modulo_();
  this->step_band_counts_(wall, now_ms);
  this->step_co2_usage_(now_ms);
  // Actualizaciones de firmware: la vencida se olvida (así la vuelta de millis no la revive) y las vigentes callan el
  // «sin señal» de su nodo y el «sin lectura» de sus sensores.
  std::set<std::string> updating;
  for (auto &d : this->registry_.devices_mut()) {
    if (!firmware_update_pending(d, now_ms)) d.update_target.clear();
    if (!d.update_target.empty()) updating.insert(d.id);
  }
  this->room_.alerts().set_updating(std::move(updating));
  this->review_rule_settings_(wall, now_ms);
  this->room_.tick(wall, now_ms);
  this->persist_light_level_(wall, now_ms);
  this->persist_manuals_(now_ms);
  this->persist_irrigation_active_(now_ms);
  this->capture_analysis_context_(wall, now_ms);
  this->step_aire_(wall, now_ms);
  this->step_rule_settings_(wall, now_ms);
  this->step_restarts_(wall, now_ms);
  this->step_log_unsaved_(now_ms);
  this->step_co2_hour_(now_ms);
  this->delivery_.tick(this->settings_, now_ms);
  if (this->shortcut_active_(wall, now_ms) && this->room_.normal_levels() != this->shortcut_normal_levels_)
    this->save_shortcut_();

  std::map<std::string, std::vector<std::string>> next_members;
  for (const auto &controller : this->room_.controllers()) {
    const auto &cfg = controller.config();
    if (cfg.source.op != SourceOp::AVERAGE && cfg.source.op != SourceOp::MIN && cfg.source.op != SourceOp::MAX &&
        cfg.source.op != SourceOp::FIRST)
      continue;
    auto used = source_members(this->room_.signals(), cfg.source, cfg.variable, now_ms, this->room_.leaf_offset_now());
    std::sort(used.begin(), used.end());
    const auto prev = this->members_.find(cfg.id);
    const std::vector<std::string> empty;
    const auto &old = prev == this->members_.end() ? empty : prev->second;
    if (used != old) {
      JsonDocument d; auto b = d["before"].to<JsonArray>(); auto a = d["after"].to<JsonArray>();
      for (const auto &p : old) b.add(p);
      for (const auto &p : used) a.add(p);
      this->event_("members:" + cfg.id, to_json(d), to_string(cfg.source.op), wall, now_ms);
    }
    next_members[cfg.id] = std::move(used);
  }
  this->members_ = std::move(next_members);

  // Derivadas internas conservan su snapshot por minuto. No son recepciones de sensores (n=0).
  if (!this->sampled_once_ || ms_since(this->last_sample_ms_, now_ms) >= kSensorLogEveryMs) {
    this->sampled_once_ = true;
    this->last_sample_ms_ = now_ms;
    this->room_.signals().for_each(now_ms, [&](const std::string &key, float value, uint32_t, bool fresh) {
      if (!fresh || this->room_.received_sensor(key))
        return;
      {
        LogRecord r;
        r.time_valid = wall.valid;
        r.epoch_s = wall.valid ? wall.epoch_s : 0;
        r.day = wall.day;
        r.sec_of_day = wall.sec_of_day;
        r.ms = now_ms;
        r.kind = LogKind::SENSOR;
        r.id = key;
        char buf[24];
        snprintf(buf, sizeof(buf), "%.7g", static_cast<double>(value));
        r.value = buf;
        r.aggregate = true; r.min = value; r.max = value; r.cause = "derived";
        this->log_adapter_.append(r);
      }
    });
  }

  this->queue_protection_reads_(now_ms);
  for (auto &request : this->gateway_.due(now_ms)) {
    if (request.purpose == HttpRequest::Purpose::HEARTBEAT)
      if (const Device *device = this->registry_.find(request.device))
        request.body = con_calefactores(this->heartbeat_body_(wall, now_ms), *device);
    this->outbox_.push_back(std::move(request));
  }
}

std::string request_label(const HttpRequest &request) {
  // A Telegram, la ruta lleva el token (/bot<TOKEN>/<método>): queda sólo el método.
  if (request.host == "api.telegram.org") {
    const size_t barra = request.path.rfind('/');
    const std::string metodo = barra == std::string::npos ? "" : request.path.substr(barra + 1, request.path.find('?', barra) - barra - 1);
    return request.device + " /bot***/" + metodo;
  }
  return request.device + " " + request.path;
}

bool wants_response(HttpRequest::Purpose purpose) {
  return purpose == HttpRequest::Purpose::POLL || purpose == HttpRequest::Purpose::PROBE ||
         purpose == HttpRequest::Purpose::TELEGRAM || purpose == HttpRequest::Purpose::HEARTBEAT ||
         purpose == HttpRequest::Purpose::TELEGRAM_CHATS || purpose == HttpRequest::Purpose::PROTECTION;
}

bool wants_response(const HttpRequest &request) {
  return wants_response(request.purpose) ||
         (request.purpose == HttpRequest::Purpose::COMMAND &&
          (request.tag != 0 || request.assumed || request.command.confirm != 0));
}

}  // namespace cp
