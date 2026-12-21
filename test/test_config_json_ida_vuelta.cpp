#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <ArduinoJson.h>

#include "config_json.h"
#include "harness.h"

using namespace cp;

namespace {

Rule rule_with(Trigger t, std::vector<Condition> c, std::vector<Action> a) {
  Rule r;
  r.id = "r-1";
  r.name = "Regla de prueba";
  r.trigger = std::move(t);
  r.conditions = std::move(c);
  // Una regla sin "Hacer" no se lee: el codec la rechaza. Se pone una acción neutra si no hay ninguna.
  if (a.empty()) {
    Action notify;
    notify.kind = ActionKind::NOTIFY;
    notify.text = "x";
    a.push_back(notify);
  }
  r.actions = std::move(a);
  return r;
}

// Escribe las reglas y las lee de vuelta. ok = la lectura no dio error.
bool rules_roundtrip(const std::vector<Rule> &in, std::vector<Rule> &out, std::string &err) {
  JsonDocument doc;
  write_rules(doc.to<JsonObject>(), in);
  return read_rules(doc.as<JsonObjectConst>(), out, err);
}

Trigger trigger_rt(const Trigger &t, bool &ok) {
  std::vector<Rule> out;
  std::string err;
  ok = rules_roundtrip({rule_with(t, {}, {})}, out, err) && out.size() == 1;
  return ok ? out[0].trigger : Trigger{};
}

Condition condition_rt(const Condition &c, bool &ok) {
  std::vector<Rule> out;
  std::string err;
  ok = rules_roundtrip({rule_with(Trigger{}, {c}, {})}, out, err) && out.size() == 1 &&
       out[0].conditions.size() == 1;
  return ok ? out[0].conditions[0] : Condition{};
}

Action action_rt(const Action &a, bool &ok) {
  std::vector<Rule> out;
  std::string err;
  ok = rules_roundtrip({rule_with(Trigger{}, {}, {a})}, out, err) && out.size() == 1 &&
       out[0].actions.size() == 1;
  return ok ? out[0].actions[0] : Action{};
}

}  // namespace

// ---- Trigger ----

TEST_CASE("config ida y vuelta: trigger sensor con todos los campos") {
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "clima1/rh";
  t.compare = Compare::BELOW;
  t.value = 60.5f;
  t.sustain_ms = 120000;
  t.hysteresis_pct = 3.5f;
  bool ok = false;
  Trigger r = trigger_rt(t, ok);
  CHECK(ok);
  CHECK(r.kind == TriggerKind::SENSOR);
  CHECK(r.key == "clima1/rh");
  CHECK(r.compare == Compare::BELOW);
  CHECK_NEAR(r.value, 60.5f, 1e-3f);
  CHECK(r.sustain_ms == 120000u);
  CHECK_NEAR(r.hysteresis_pct, 3.5f, 1e-3f);
}

TEST_CASE("config ida y vuelta: trigger luz que se apagan con offset") {
  Trigger t;
  t.kind = TriggerKind::LIGHT;
  t.light_on = false;
  t.offset_min = -15;
  bool ok = false;
  Trigger r = trigger_rt(t, ok);
  CHECK(ok);
  CHECK(r.kind == TriggerKind::LIGHT);
  CHECK(r.light_on == false);
  CHECK(r.offset_min == -15);
}

TEST_CASE("config ida y vuelta: trigger hora del dia") {
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 1230;
  bool ok = false;
  Trigger r = trigger_rt(t, ok);
  CHECK(ok);
  CHECK(r.kind == TriggerKind::TIME_OF_DAY);
  CHECK(r.minute_of_day == 1230);
}

TEST_CASE("config ida y vuelta: trigger dispositivo que pasa a apagado") {
  Trigger t;
  t.kind = TriggerKind::DEVICE;
  t.output = "switch/Bomba";
  t.state_on = false;
  bool ok = false;
  Trigger r = trigger_rt(t, ok);
  CHECK(ok);
  CHECK(r.kind == TriggerKind::DEVICE);
  CHECK(r.output == "switch/Bomba");
  CHECK(r.state_on == false);
}

TEST_CASE("config ida y vuelta: trigger intervalo") {
  Trigger t;
  t.kind = TriggerKind::INTERVAL;
  t.every_ms = 900000;
  bool ok = false;
  Trigger r = trigger_rt(t, ok);
  CHECK(ok);
  CHECK(r.kind == TriggerKind::INTERVAL);
  CHECK(r.every_ms == 900000u);
}

// conducta actual: un "kind" fuera de la tabla hace fallar la lectura de todas las reglas.
TEST_CASE("config ida y vuelta: trigger con kind inválido") {
  std::vector<Rule> in = {rule_with(Trigger{}, {}, {})};
  JsonDocument doc;
  write_rules(doc.to<JsonObject>(), in);
  doc["rules"][0]["when"]["kind"] = "nope";
  std::vector<Rule> out;
  std::string err;
  CHECK(!read_rules(doc.as<JsonObjectConst>(), out, err));  // conducta actual
  CHECK(err.find("no válido") != std::string::npos);        // conducta actual
}

// ---- Condition ----

TEST_CASE("config ida y vuelta: condition franja horaria que cruza medianoche") {
  Condition c;
  c.kind = ConditionKind::TIME_BETWEEN;
  c.from_min = 1380;
  c.to_min = 360;
  c.all_day = false;
  bool ok = false;
  Condition r = condition_rt(c, ok);
  CHECK(ok);
  CHECK(r.kind == ConditionKind::TIME_BETWEEN);
  CHECK(r.from_min == 1380);
  CHECK(r.to_min == 360);
  CHECK(r.all_day == false);
}

TEST_CASE("config ida y vuelta: condition sensor con comparación y valor") {
  Condition c;
  c.kind = ConditionKind::SENSOR;
  c.key = "clima1/co2";
  c.compare = Compare::ABOVE;
  c.value = 1200.0f;
  bool ok = false;
  Condition r = condition_rt(c, ok);
  CHECK(ok);
  CHECK(r.kind == ConditionKind::SENSOR);
  CHECK(r.key == "clima1/co2");
  CHECK(r.compare == Compare::ABOVE);
  CHECK_NEAR(r.value, 1200.0f, 1e-3f);
}

TEST_CASE("config ida y vuelta: condition día del ciclo con rango") {
  Condition c;
  c.kind = ConditionKind::DAY;
  c.day_of = DaySource::PHASE;
  c.day_from = 3;
  c.day_to = 10;
  bool ok = false;
  Condition r = condition_rt(c, ok);
  CHECK(ok);
  CHECK(r.kind == ConditionKind::DAY);
  CHECK(r.day_of == DaySource::PHASE);
  CHECK(r.day_from == 3);
  CHECK(r.day_to == 10);
}

TEST_CASE("config ida y vuelta: condition fase, luces y dispositivo") {
  Condition fase;
  fase.kind = ConditionKind::PHASE;
  fase.phase = "flora";
  bool ok = false;
  Condition r = condition_rt(fase, ok);
  CHECK(ok);
  CHECK(r.kind == ConditionKind::PHASE);
  CHECK(r.phase == "flora");

  Condition luces;
  luces.kind = ConditionKind::LIGHTS;
  luces.on = false;
  r = condition_rt(luces, ok);
  CHECK(ok);
  CHECK(r.kind == ConditionKind::LIGHTS);
  CHECK(r.on == false);

  Condition disp;
  disp.kind = ConditionKind::DEVICE;
  disp.output = "switch/Extractor";
  disp.on = true;
  r = condition_rt(disp, ok);
  CHECK(ok);
  CHECK(r.kind == ConditionKind::DEVICE);
  CHECK(r.output == "switch/Extractor");
  CHECK(r.on == true);
}

// conducta actual: un "kind" de condición fuera de la tabla hace fallar la lectura.
TEST_CASE("config ida y vuelta: condition con kind inválido") {
  std::vector<Rule> in = {rule_with(Trigger{}, {Condition{}}, {})};
  JsonDocument doc;
  write_rules(doc.to<JsonObject>(), in);
  doc["rules"][0]["if"][0]["kind"] = "nope";
  std::vector<Rule> out;
  std::string err;
  CHECK(!read_rules(doc.as<JsonObjectConst>(), out, err));  // conducta actual
  CHECK(err.find("no válido") != std::string::npos);        // conducta actual
}

// ---- Action ----

TEST_CASE("config ida y vuelta: action switch con salida y duración") {
  Action a;
  a.kind = ActionKind::SWITCH;
  a.output = "switch/Bomba";
  a.on = false;
  a.duration_ms = 60000;
  bool ok = false;
  Action r = action_rt(a, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::SWITCH);
  CHECK(r.output == "switch/Bomba");
  CHECK(r.on == false);
  CHECK(r.duration_ms == 60000u);
}

TEST_CASE("config ida y vuelta: action switch de grupo role otro") {
  Action a;
  a.kind = ActionKind::SWITCH;
  a.group = "Ventilación";
  a.on = true;
  bool ok = false;
  Action r = action_rt(a, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::SWITCH);
  CHECK(r.group == "Ventilación");
  CHECK(r.output.empty());
  CHECK(r.on == true);
}

TEST_CASE("config ida y vuelta: action set target con controlador, fase y consignas") {
  Action a;
  a.kind = ActionKind::SET_TARGET;
  a.controller = "clima1";
  a.phase = "flora";
  a.day = 26.5f;
  a.night = 19.0f;
  bool ok = false;
  Action r = action_rt(a, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::SET_TARGET);
  CHECK(r.controller == "clima1");
  CHECK(r.phase == "flora");
  CHECK_NEAR(r.day, 26.5f, 1e-3f);
  CHECK_NEAR(r.night, 19.0f, 1e-3f);
}

TEST_CASE("config ida y vuelta: action dim con rampa e ir con temperatura") {
  Action d;
  d.kind = ActionKind::DIM;
  d.output = "light/Dimmer";
  d.level_pct = 40.0f;
  d.ramp_ms = 120000;
  bool ok = false;
  Action r = action_rt(d, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::DIM);
  CHECK(r.output == "light/Dimmer");
  CHECK_NEAR(r.level_pct, 40.0f, 1e-3f);
  CHECK(r.ramp_ms == 120000u);

  Action ir;
  ir.kind = ActionKind::IR;
  ir.output = "ir/Split";
  ir.ir_mode = "cool";
  ir.ir_temp_c = 22.0f;
  r = action_rt(ir, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::IR);
  CHECK(r.output == "ir/Split");
  CHECK(r.ir_mode == "cool");
  CHECK_NEAR(r.ir_temp_c, 22.0f, 1e-3f);
}

TEST_CASE("config ida y vuelta: action notify y enable rule") {
  Action n;
  n.kind = ActionKind::NOTIFY;
  n.text = "Riego listo";
  bool ok = false;
  Action r = action_rt(n, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::NOTIFY);
  CHECK(r.text == "Riego listo");

  Action e;
  e.kind = ActionKind::ENABLE_RULE;
  e.rule = "r-2";
  e.on = false;
  r = action_rt(e, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::ENABLE_RULE);
  CHECK(r.rule == "r-2");
  CHECK(r.on == false);
}

TEST_CASE("config ida y vuelta: action setting") {
  Action a;
  a.kind = ActionKind::SET_SETTING;
  a.output = "aire1/aire";
  a.entity = "select/Ventilador";
  a.value = "Media";
  bool ok = false;
  const Action r = action_rt(a, ok);
  CHECK(ok);
  CHECK(r.kind == ActionKind::SET_SETTING);
  CHECK(r.output == "aire1/aire");
  CHECK(r.entity == "select/Ventilador");
  CHECK(r.value == "Media");
}

// conducta actual: un "kind" de acción fuera de la tabla hace fallar la lectura.
TEST_CASE("config ida y vuelta: action con kind inválido") {
  std::vector<Rule> in = {rule_with(Trigger{}, {}, {Action{}})};
  JsonDocument doc;
  write_rules(doc.to<JsonObject>(), in);
  doc["rules"][0]["do"][0]["kind"] = "nope";
  std::vector<Rule> out;
  std::string err;
  CHECK(!read_rules(doc.as<JsonObjectConst>(), out, err));  // conducta actual
  CHECK(err.find("no válido") != std::string::npos);        // conducta actual
}

// ---- Setpoint (dentro de la fase) ----

TEST_CASE("config ida y vuelta: setpoint por VPD de día y por RH de noche en una fase") {
  Phase p;
  p.name = "flora";
  p.lights_on_minute = 360;
  p.light_minutes = 1080;
  p.light_pct = 70;
  p.duration_days = 40;
  p.started_on = "2026-09-01";
  p.day = setpoint_by_vpd(26.0f, 1.2f);
  p.night = setpoint_by_rh(20.0f, 65.0f);

  JsonDocument doc;
  write_phase(doc.to<JsonObject>(), p);
  Phase r;
  std::string err;
  bool ok = read_phase(doc.as<JsonObjectConst>(), r, err);
  CHECK_EQ(err, std::string(""));
  CHECK(ok);
  CHECK(r.name == "flora");
  CHECK(r.lights_on_minute == 360);
  CHECK(r.light_minutes == 1080);
  CHECK(r.light_pct == 70);
  CHECK(r.duration_days == 40);
  CHECK(r.started_on == "2026-09-01");
  CHECK(r.day.by == HumidityBy::VPD);
  CHECK_NEAR(r.day.temp_c, 26.0f, 1e-3f);
  CHECK_NEAR(r.day.vpd_kpa, 1.2f, 1e-3f);
  CHECK(r.night.by == HumidityBy::RH);
  CHECK_NEAR(r.night.temp_c, 20.0f, 1e-3f);
  CHECK_NEAR(r.night.rh_pct, 65.0f, 1e-3f);
}

// conducta actual: un setpoint sin "temp" hace fallar la lectura de la fase.
TEST_CASE("config ida y vuelta: setpoint sin temperatura") {
  Phase p;
  p.name = "veg";
  p.day = setpoint_by_rh(24.0f, 60.0f);
  p.night = setpoint_by_rh(20.0f, 60.0f);
  JsonDocument doc;
  write_phase(doc.to<JsonObject>(), p);
  doc["day"].as<JsonObject>().remove("temp");
  Phase r;
  std::string err;
  bool ok = read_phase(doc.as<JsonObjectConst>(), r, err);
  CHECK(!ok);                                                  // conducta actual
  CHECK(err.find("faltan objetivos de clima") != std::string::npos);  // conducta actual
}

// ---- Irrigation settings ----

TEST_CASE("config ida y vuelta: ajustes de riego no default") {
  RoomSettings in;
  in.flow_check_s = 45;
  in.flow_min = 1.5f;
  in.grace_s = 600;
  JsonDocument doc;
  write_room_settings(doc.to<JsonObject>(), in);
  RoomSettings out;
  std::string err;
  bool ok = read_irrigation_settings(doc.as<JsonObjectConst>(), out, err);
  CHECK(ok);
  CHECK(out.flow_check_s == 45u);
  CHECK_NEAR(out.flow_min, 1.5f, 1e-3f);
  CHECK(out.grace_s == 600u);
}

// conducta actual: fuera de rango falla y no toca `out` (ningún campo queda a medio aplicar).
TEST_CASE("config ida y vuelta: ajustes de riego con chequeo de flujo fuera de rango") {
  JsonDocument doc;
  doc["flow_check_s"] = 200;
  doc["flow_min"] = 1.5;
  RoomSettings out;
  out.flow_min = 0.5f;
  std::string err;
  bool ok = read_irrigation_settings(doc.as<JsonObjectConst>(), out, err);
  CHECK(!ok);                                                    // conducta actual
  CHECK(err.find("chequeo de flujo") != std::string::npos);      // conducta actual
  CHECK_NEAR(out.flow_min, 0.5f, 1e-3f);                         // conducta actual
}

// ---- Aire (vía master settings) ----

TEST_CASE("config ida y vuelta: ajustes de aire en modo fijo con equipo y puntos") {
  MasterSettings in;
  in.aire.enabled = true;
  in.aire.mode = AireMode::FIXED;
  in.aire.band_c = 0.8f;
  in.aire.step_min = 20;
  in.aire.window_min = 10;
  in.aire.min_c = 21.0f;
  in.aire.max_c = 28.0f;
  in.aire.fixed_day_c = 26.0f;
  in.aire.fixed_night_c = 21.5f;
  in.aire.emergency_c = 31.0f;
  in.aire.emergency_min = 5;
  in.aire.alarm_c = 33.0f;
  in.aire.no_response_min = 120;
  in.aire.points = {"canopy1", "canopy2"};
  in.aire.equipment.device = "aire1";
  in.aire.equipment.protocol = "zigbee";
  in.aire.equipment.type = "Frío y calor";
  in.aire.equipment.tested_at = 1700000000;

  JsonDocument doc;
  write_master_settings(doc.to<JsonObject>(), in, true);
  MasterSettings out;
  std::string err;
  bool ok = read_master_settings(doc.as<JsonObjectConst>(), out, err);
  CHECK_EQ(err, std::string(""));
  CHECK(ok);
  CHECK(out.aire.enabled == true);
  CHECK(out.aire.mode == AireMode::FIXED);
  CHECK_NEAR(out.aire.band_c, 0.8f, 1e-3f);
  CHECK(out.aire.step_min == 20u);
  CHECK(out.aire.window_min == 10u);
  CHECK_NEAR(out.aire.min_c, 21.0f, 1e-3f);
  CHECK_NEAR(out.aire.max_c, 28.0f, 1e-3f);
  CHECK_NEAR(out.aire.fixed_day_c, 26.0f, 1e-3f);
  CHECK_NEAR(out.aire.fixed_night_c, 21.5f, 1e-3f);
  CHECK_NEAR(out.aire.emergency_c, 31.0f, 1e-3f);
  CHECK(out.aire.emergency_min == 5u);
  CHECK_NEAR(out.aire.alarm_c, 33.0f, 1e-3f);
  CHECK(out.aire.no_response_min == 120u);
  CHECK(out.aire.points.size() == 2u);
  CHECK(out.aire.equipment.device == "aire1");
  CHECK(out.aire.equipment.protocol == "zigbee");
  CHECK(out.aire.equipment.type == "Frío y calor");
  CHECK(out.aire.equipment.tested_at == 1700000000);
}

// conducta actual: "enabled" con tipo no booleano hace fallar la lectura del master con error de aire.
TEST_CASE("config ida y vuelta: aire con enabled de tipo inválido") {
  MasterSettings in;
  JsonDocument doc;
  write_master_settings(doc.to<JsonObject>(), in, true);
  doc["aire"]["enabled"] = "si";
  MasterSettings out;
  std::string err;
  bool ok = read_master_settings(doc.as<JsonObjectConst>(), out, err);
  CHECK(!ok);                                              // conducta actual
  CHECK(err.find("aire.enabled") != std::string::npos);   // conducta actual
}
