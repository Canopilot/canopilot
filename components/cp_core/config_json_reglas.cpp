#include "config_json.h"

#include <cmath>

#include "config_codec.h"
#include "config_json_internal.h"

namespace cp {

using namespace config_json_detail;

namespace {

// minutos (pueden tener decimales) -> ms. false si es negativo o no es número.
bool minutes_to_ms(JsonVariantConst v, uint32_t &ms, bool required_positive) {
  float min = 0.0f;
  if (v.isNull() && !required_positive) {
    ms = 0;
    return true;
  }
  if (!finite_number(v, min) || min < 0.0f || (required_positive && min <= 0.0f) || min > 7.0f * 24.0f * 60.0f)
    return false;
  ms = static_cast<uint32_t>(std::lround(min * 60000.0f));
  return min == 0.0f || ms > 0;
}

const Named COMPARES[] = {{"above", static_cast<int>(Compare::ABOVE)}, {"below", static_cast<int>(Compare::BELOW)}};
const Named TRIGGERS[] = {{"time", static_cast<int>(TriggerKind::TIME_OF_DAY)},
                          {"light", static_cast<int>(TriggerKind::LIGHT)},
                          {"sensor", static_cast<int>(TriggerKind::SENSOR)},
                          {"device", static_cast<int>(TriggerKind::DEVICE)},
                          {"every", static_cast<int>(TriggerKind::INTERVAL)}};
const Named CONDITIONS[] = {{"lights", static_cast<int>(ConditionKind::LIGHTS)},
                            {"phase", static_cast<int>(ConditionKind::PHASE)},
                            {"between", static_cast<int>(ConditionKind::TIME_BETWEEN)},
                            {"sensor", static_cast<int>(ConditionKind::SENSOR)},
                            {"device", static_cast<int>(ConditionKind::DEVICE)},
                            {"day", static_cast<int>(ConditionKind::DAY)}};
const Named DAY_SOURCES[] = {{"cycle", static_cast<int>(DaySource::CYCLE)}, {"phase", static_cast<int>(DaySource::PHASE)}};
const Named ACTIONS[] = {{"switch", static_cast<int>(ActionKind::SWITCH)},
                         {"target", static_cast<int>(ActionKind::SET_TARGET)},
                         {"dim", static_cast<int>(ActionKind::DIM)},
                         {"ir", static_cast<int>(ActionKind::IR)},
                         {"notify", static_cast<int>(ActionKind::NOTIFY)},
                         {"rule", static_cast<int>(ActionKind::ENABLE_RULE)},
                         {"setting", static_cast<int>(ActionKind::SET_SETTING)}};

// Un límite de días: ausente o null = sin límite (0); si no, un entero de 1 a 999.
bool day_bound(JsonVariantConst v, int32_t &out) {
  out = 0;
  if (v.isUnbound() || v.isNull()) return true;
  if (!v.is<int>() || v.as<int>() < 1 || v.as<int>() > 999) return false;
  out = v.as<int>();
  return true;
}

bool valid_signal_key(const std::string &key) {
  return valid_key(key) || (key.size() > 5 && key.compare(key.size() - 5, 5, "_duty") == 0 &&
                            valid_key(key.substr(0, key.size() - 5)));
}

}  // namespace

// ---- sensores virtuales -------------------------------------------------------------------------

void write_virtuals(JsonObject root, const std::vector<VirtualSensor> &virtuals) {
  JsonArray arr = root["virtuals"].to<JsonArray>();
  for (const auto &v : virtuals) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = v.id;
    o["name"] = v.name.empty() ? v.id : v.name;
    o["op"] = to_string(v.source.op);
    JsonArray points = o["points"].to<JsonArray>();
    for (const auto &p : v.source.points)
      points.add(p);
    if (v.same_air) o["same_air"] = true;
  }
}

bool read_virtuals(JsonObjectConst root, std::vector<VirtualSensor> &out, std::string &error, bool validate) {
  if (!root["virtuals"].is<JsonArrayConst>()) {
    error = "falta la lista de virtuales";
    return false;
  }
  if (root["virtuals"].size() > 64) {
    error = "como mucho 64 sensores virtuales";
    return false;
  }
  std::vector<VirtualSensor> list;
  for (JsonObjectConst o : root["virtuals"].as<JsonArrayConst>()) {
    VirtualSensor v;
    v.id = str(o["id"]);
    v.name = str(o["name"]);
    if (v.name.empty()) v.name = v.id;
    int op = 0;
    if (!from_table(str(o["op"]), SOURCE_OPS, TABLE_SIZE(SOURCE_OPS), op)) {
      error = "virtual " + v.id + ": operación no válida: \"" + str(o["op"]) + "\"";
      return false;
    }
    v.source.op = static_cast<SourceOp>(op);
    for (JsonVariantConst p : o["points"].as<JsonArrayConst>())
      v.source.points.push_back(str(p));
    v.same_air = v.source.op == SourceOp::FIRST && (o["same_air"] | false);
    list.push_back(std::move(v));
  }
  if (validate && !validate_virtuals(list, error))
    return false;
  out = std::move(list);
  return true;
}

// ---- reglas -------------------------------------------------------------------------------------

namespace {

void write_trigger(JsonObject o, const Trigger &t) {
  o["kind"] = to_table(static_cast<int>(t.kind), TRIGGERS, TABLE_SIZE(TRIGGERS));
  switch (t.kind) {
    case TriggerKind::TIME_OF_DAY:
      o["at"] = hhmm(t.minute_of_day);
      break;
    case TriggerKind::LIGHT:
      o["light"] = t.light_on ? "on" : "off";
      o["offset_min"] = t.offset_min;
      break;
    case TriggerKind::SENSOR:
      o["key"] = t.key;
      o["compare"] = to_table(static_cast<int>(t.compare), COMPARES, TABLE_SIZE(COMPARES));
      o["value"] = t.value;
      o["sustain_min"] = t.sustain_ms / 60000.0f;
      if (t.sustain_ramp) o["sustain_ramp"] = true;  // sin la casilla no aparece: las reglas de antes no cambian
      o["hysteresis_pct"] = t.hysteresis_pct;
      break;
    case TriggerKind::DEVICE:
      o["output"] = t.output;
      o["state"] = t.state_on ? "on" : "off";
      break;
    case TriggerKind::INTERVAL:
      o["minutes"] = t.every_ms / 60000.0f;
      break;
  }
}

bool read_trigger(JsonObjectConst o, Trigger &t, std::string &error) {
  if (!o["group"].isUnbound()) { error = "los grupos sólo se admiten en acciones prender/apagar"; return false; }
  READ_ENUM(o["kind"], TRIGGERS, TriggerKind, t.kind, "\"Cuando\"");
  switch (t.kind) {
    case TriggerKind::TIME_OF_DAY:
      if (!parse_hhmm(o["at"], t.minute_of_day)) {
        error = "\"Cuando\" a una hora: falta la hora HH:MM";
        return false;
      }
      return true;
    case TriggerKind::LIGHT:
      t.light_on = str(o["light"], "on") != "off";
      // Lo que no es entero no se redondea ni se toma como 0: la regla dispararía justo en el cambio de luces.
      if (!o["offset_min"].isNull() && !o["offset_min"].is<int>()) {
        error = "\"Cuando\" de luz: el offset tiene que ser un número entero de minutos";
        return false;
      }
      t.offset_min = o["offset_min"].as<int>();
      if (t.offset_min < -12 * 60 || t.offset_min > 12 * 60) {
        error = "\"Cuando\" de luz: el offset tiene que estar entre -720 y 720 min";
        return false;
      }
      return true;
    case TriggerKind::SENSOR:
      t.key = str(o["key"]);
      READ_ENUM(o["compare"], COMPARES, Compare, t.compare, "comparación");
      if (!o["hysteresis_pct"].isNull() &&
          (!finite_number(o["hysteresis_pct"], t.hysteresis_pct) || t.hysteresis_pct < 0.0f)) {
        error = "histéresis de rearme no válida";
        return false;
      }
      t.sustain_ramp = o["sustain_ramp"].is<bool>() && o["sustain_ramp"].as<bool>();
      if (!valid_signal_key(t.key) || !finite_number(o["value"], t.value) ||
          !minutes_to_ms(o["sustain_min"], t.sustain_ms, false)) {
        error = "\"Cuando\" de sensor: falta sensor, valor o minutos sostenido";
        return false;
      }
      return true;
    case TriggerKind::DEVICE:
      t.output = str(o["output"]);
      t.state_on = str(o["state"], "on") != "off";
      if (!valid_key(t.output)) {
        error = "\"Cuando\" de equipo: falta el equipo";
        return false;
      }
      return true;
    case TriggerKind::INTERVAL:
      if (!minutes_to_ms(o["minutes"], t.every_ms, true)) {
        error = "\"Cuando\" cada N minutos: faltan los minutos";
        return false;
      }
      return true;
  }
  return false;
}

void write_condition(JsonObject o, const Condition &c) {
  o["kind"] = to_table(static_cast<int>(c.kind), CONDITIONS, TABLE_SIZE(CONDITIONS));
  switch (c.kind) {
    case ConditionKind::LIGHTS:
      o["on"] = c.on;
      break;
    case ConditionKind::PHASE:
      o["phase"] = c.phase;
      break;
    case ConditionKind::TIME_BETWEEN:
      o["from"] = hhmm(c.from_min);
      o["to"] = hhmm(c.to_min);
      if (c.all_day)
        o["all_day"] = true;
      break;
    case ConditionKind::SENSOR:
      o["key"] = c.key;
      o["compare"] = to_table(static_cast<int>(c.compare), COMPARES, TABLE_SIZE(COMPARES));
      o["value"] = c.value;
      break;
    case ConditionKind::DEVICE:
      o["output"] = c.output;
      o["on"] = c.on;
      break;
    case ConditionKind::DAY:
      o["of"] = to_table(static_cast<int>(c.day_of), DAY_SOURCES, TABLE_SIZE(DAY_SOURCES));
      if (c.day_from != 0)
        o["from"] = c.day_from;
      if (c.day_to != 0)
        o["to"] = c.day_to;
      break;
  }
}

bool read_condition(JsonObjectConst o, Condition &c, std::string &error) {
  if (!o["group"].isUnbound()) { error = "los grupos sólo se admiten en acciones prender/apagar"; return false; }
  READ_ENUM(o["kind"], CONDITIONS, ConditionKind, c.kind, "\"Si\"");
  if ((c.kind == ConditionKind::LIGHTS || c.kind == ConditionKind::DEVICE) &&
      !o["on"].isUnbound() && !o["on"].is<bool>()) {
    error = "\"Si\": on tiene que ser true o false";
    return false;
  }
  switch (c.kind) {
    case ConditionKind::LIGHTS:
      c.on = o["on"].is<bool>() ? o["on"].as<bool>() : true;
      return true;
    case ConditionKind::PHASE:
      c.phase = str(o["phase"]);
      if (!valid_key(c.phase)) {
        error = "\"Si\" la fase es: falta la fase";
        return false;
      }
      return true;
    case ConditionKind::TIME_BETWEEN:
      if (!parse_hhmm(o["from"], c.from_min) || !parse_hhmm(o["to"], c.to_min)) {
        error = "\"Si\" entre horas: faltan las horas HH:MM";
        return false;
      }
      if (!o["all_day"].isUnbound() && !o["all_day"].is<bool>()) {
        error = "\"Si\" entre horas: todo el dia tiene que ser verdadero o falso";
        return false;
      }
      c.all_day = o["all_day"].as<bool>();
      if ((c.from_min == c.to_min) != c.all_day) {
        error = "\"Si\" entre horas: elegi todo el dia o pone dos horas distintas";
        return false;
      }
      return true;
    case ConditionKind::SENSOR:
      c.key = str(o["key"]);
      READ_ENUM(o["compare"], COMPARES, Compare, c.compare, "comparación");
      if (!valid_signal_key(c.key) || !finite_number(o["value"], c.value)) {
        error = "\"Si\" de sensor: falta sensor o valor";
        return false;
      }
      return true;
    case ConditionKind::DEVICE:
      c.output = str(o["output"]);
      c.on = o["on"].is<bool>() ? o["on"].as<bool>() : true;
      if (!valid_key(c.output)) {
        error = "\"Si\" de equipo: falta el equipo";
        return false;
      }
      return true;
    case ConditionKind::DAY:
      READ_ENUM(o["of"], DAY_SOURCES, DaySource, c.day_of, "\"Si\" de dia: la cuenta");
      if (!day_bound(o["from"], c.day_from) || !day_bound(o["to"], c.day_to)) {
        error = "\"Si\" de dia: desde y hasta son dias de 1 a 999";
        return false;
      }
      if (c.day_from == 0 && c.day_to == 0) {
        error = "\"Si\" de dia: falta desde o hasta";
        return false;
      }
      if (c.day_from != 0 && c.day_to != 0 && c.day_from > c.day_to) {
        error = "\"Si\" de dia: desde tiene que ser menor o igual que hasta";
        return false;
      }
      return true;
  }
  return false;
}

void write_action(JsonObject o, const Action &a) {
  o["kind"] = to_table(static_cast<int>(a.kind), ACTIONS, TABLE_SIZE(ACTIONS));
  switch (a.kind) {
    case ActionKind::SWITCH:
      if (a.group.empty()) o["output"] = a.output;
      else o["group"] = a.group;
      o["on"] = a.on;
      o["minutes"] = a.duration_ms / 60000.0f;
      break;
    case ActionKind::SET_TARGET:
      o["controller"] = a.controller;
      o["phase"] = a.phase;
      put_float_or_null(o, "day", a.day);
      put_float_or_null(o, "night", a.night);
      break;
    case ActionKind::DIM:
      o["output"] = a.output;
      o["percent"] = a.level_pct;
      o["ramp_min"] = a.ramp_ms / 60000.0f;
      break;
    case ActionKind::IR:
      o["output"] = a.output;
      o["mode"] = a.ir_mode;
      put_float_or_null(o, "temp", a.ir_temp_c);
      break;
    case ActionKind::NOTIFY:
      o["text"] = a.text;
      break;
    case ActionKind::ENABLE_RULE:
      o["rule"] = a.rule;
      o["on"] = a.on;
      break;
    case ActionKind::SET_SETTING:
      o["output"] = a.output;
      o["entity"] = a.entity;
      o["value"] = a.value;
      break;
  }
}

bool read_action(JsonObjectConst o, Action &a, std::string &error) {
  READ_ENUM(o["kind"], ACTIONS, ActionKind, a.kind, "\"Hacer\"");
  if (!o["group"].isUnbound() && a.kind != ActionKind::SWITCH) {
    error = "los grupos sólo se admiten en acciones prender/apagar"; return false;
  }
  float f = NAN;
  switch (a.kind) {
    case ActionKind::SWITCH:
      a.output = str(o["output"]);
      a.group = str(o["group"]);
      a.on = o["on"].is<bool>() ? o["on"].as<bool>() : true;
      if ((!o["group"].isUnbound()
               ? !o["output"].isUnbound() || a.group.empty() || a.group.size() > kMaxLabelLength ||
                     a.group.find_first_not_of(" \t\r\n") == std::string::npos
               : !valid_key(a.output)) || !minutes_to_ms(o["minutes"], a.duration_ms, false)) {
        error = "\"Hacer\" prender/apagar: falta el equipo o los minutos no son válidos";
        return false;
      }
      return true;
    case ActionKind::SET_TARGET:
      a.controller = str(o["controller"]);
      a.phase = str(o["phase"]);
      a.day = finite_number(o["day"], f) ? f : NAN;
      a.night = finite_number(o["night"], f) ? f : NAN;
      if (!valid_key(a.controller) || (std::isnan(a.day) && std::isnan(a.night))) {
        error = "\"Hacer\" cambiar objetivo: falta el controlador o un valor";
        return false;
      }
      return true;
    case ActionKind::DIM:
      a.output = str(o["output"]);
      if (!valid_key(a.output) || !finite_number(o["percent"], a.level_pct) || a.level_pct < 0.0f ||
          a.level_pct > 100.0f || !minutes_to_ms(o["ramp_min"], a.ramp_ms, false)) {
        error = "\"Hacer\" dim: falta el equipo o el porcentaje 0-100";
        return false;
      }
      return true;
    case ActionKind::IR:
      a.output = str(o["output"]);
      a.ir_mode = str(o["mode"]);
      a.ir_temp_c = finite_number(o["temp"], f) ? f : NAN;
      if (!valid_key(a.output) || (a.ir_mode != "cool" && a.ir_mode != "heat" && a.ir_mode != "dry" &&
                                   a.ir_mode != "fan" && a.ir_mode != "auto" && a.ir_mode != "off")) {
        error = "\"Hacer\" IR: falta el equipo o el modo (cool, heat, dry, fan, auto, off)";
        return false;
      }
      return true;
    case ActionKind::NOTIFY:
      a.text = str(o["text"]);
      if (a.text.empty() || a.text.size() > 512) {
        error = "\"Hacer\" avisar: falta el texto";
        return false;
      }
      return true;
    case ActionKind::ENABLE_RULE:
      a.rule = str(o["rule"]);
      a.on = o["on"].is<bool>() ? o["on"].as<bool>() : true;
      if (!valid_key(a.rule)) {
        error = "\"Hacer\" activar regla: falta la regla";
        return false;
      }
      return true;
    case ActionKind::SET_SETTING:
      a.output = str(o["output"]);
      a.entity = str(o["entity"]);
      a.value = str(o["value"]);
      // También con la regla apagada: lo que no está en la lista no entra a la configuración.
      if (!rule_setting_allowed(a.entity)) {
        error = "\"Hacer\" cambiar ajuste: una regla no puede cambiar \"" + a.entity + "\"";
        return false;
      }
      if (!valid_key(a.output) || a.value.empty() || a.value.size() > kMaxLabelLength) {
        error = "\"Hacer\" cambiar ajuste: falta el equipo o el valor";
        return false;
      }
      return true;
  }
  return false;
}

}  // namespace

void write_rules(JsonObject root, const std::vector<Rule> &rules) {
  JsonArray arr = root["rules"].to<JsonArray>();
  for (const auto &r : rules) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = r.id;
    o["name"] = r.name;
    o["enabled"] = r.enabled && !r.review;
    if (r.review) o["review"] = true;
    write_trigger(o["when"].to<JsonObject>(), r.trigger);
    JsonArray conds = o["if"].to<JsonArray>();
    for (const auto &c : r.conditions)
      write_condition(conds.add<JsonObject>(), c);
    JsonArray acts = o["do"].to<JsonArray>();
    for (const auto &a : r.actions)
      write_action(acts.add<JsonObject>(), a);
  }
}

bool read_rules(JsonObjectConst root, std::vector<Rule> &out, std::string &error) {
  if (!root["rules"].is<JsonArrayConst>()) {
    error = "falta la lista de reglas";
    return false;
  }
  std::vector<Rule> rules;
  for (JsonObjectConst o : root["rules"].as<JsonArrayConst>()) {
    Rule r;
    r.id = str(o["id"]);
    r.name = str(o["name"], r.id.c_str());
    r.enabled = o["enabled"].is<bool>() ? o["enabled"].as<bool>() : true;
    r.review = o["review"] | false;
    if (r.review) r.enabled = false;
    if (!valid_key(r.id)) {
      error = "regla sin id";
      return false;
    }
    for (const auto &other : rules) {
      if (other.id == r.id) {
        error = "regla repetida: " + r.id;
        return false;
      }
    }
    if (!o["when"].is<JsonObjectConst>() || !read_trigger(o["when"], r.trigger, error)) {
      if (error.empty())
        error = "regla " + r.id + ": falta el \"Cuando\"";
      else
        error = "regla " + r.id + ": " + error;
      return false;
    }
    if (!o["if"].isUnbound() && !o["if"].is<JsonArrayConst>()) {
      error = "regla " + r.id + ": \"Si\" tiene que ser una lista";
      return false;
    }
    for (JsonObjectConst c : o["if"].as<JsonArrayConst>()) {
      Condition cond;
      if (!read_condition(c, cond, error)) {
        error = "regla " + r.id + ": " + error;
        return false;
      }
      r.conditions.push_back(cond);
    }
    if (!o["do"].is<JsonArrayConst>() || o["do"].as<JsonArrayConst>().size() == 0) {
      error = "regla " + r.id + ": falta al menos un \"Hacer\"";
      return false;
    }
    for (JsonObjectConst a : o["do"].as<JsonArrayConst>()) {
      // "regar" se quitó de las reglas (el riego se programa en Riego): se descarta y el resto de la regla sigue.
      if (a["kind"] == "irrigate") continue;
      Action action;
      if (!read_action(a, action, error)) {
        error = "regla " + r.id + ": " + error;
        return false;
      }
      r.actions.push_back(action);
    }
    if (r.actions.empty()) {
      error = "regla " + r.id + ": falta al menos un \"Hacer\"";
      return false;
    }
    rules.push_back(std::move(r));
  }
  out = std::move(rules);
  return true;
}

}  // namespace cp
