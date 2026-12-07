#include "harness.h"
#include "config_json.h"

using namespace cp;

namespace {
bool parse_window(const std::string &fields, std::vector<Rule> &rules, std::string &error) {
  JsonDocument doc;
  const auto e = deserializeJson(doc, "{\"rules\":[{\"id\":\"ventana\",\"when\":{\"kind\":\"every\",\"minutes\":1},\"if\":[{\"kind\":\"between\"," + fields + "}],\"do\":[{\"kind\":\"notify\",\"text\":\"hola\"}]}]}");
  CHECK(!e);
  return read_rules(doc.as<JsonObjectConst>(), rules, error);
}
Rule daily_rule(bool on, int offset) {
  Rule r;
  r.id = "ancla";
  r.trigger.kind = TriggerKind::LIGHT;
  r.trigger.light_on = on;
  r.trigger.offset_min = offset;
  return r;
}
size_t tick(RulesEngine &engine, Light &light, int day, int sec, bool valid = true,
            LightEvent expected = LightEvent::NONE) {
  RuleContext ctx;
  ctx.wall.valid = valid;
  ctx.wall.day = day;
  ctx.wall.sec_of_day = sec;
  ctx.now_ms = static_cast<uint32_t>((day * 86400LL + sec) * 1000);
  ctx.light = &light;
  ctx.light_event = light.update(ctx.wall, ctx.now_ms, NAN);
  CHECK(ctx.light_event == expected);
  return engine.evaluate(ctx).size();
}
}

TEST_CASE("reglas 24 h: ventana igual requiere seleccion explicita y rechazo atomico") {
  for (const std::string &flag : {std::string(), std::string(",\"all_day\":false"), std::string(",\"all_day\":\"true\""), std::string(",\"all_day\":1")}) {
    Rule sentinel;
    sentinel.id = "conservar";
    std::vector<Rule> rules{sentinel};
    std::string error;
    CHECK(!parse_window("\"from\":\"08:00\",\"to\":\"08:00\"" + flag, rules, error));
    CHECK_EQ(rules.size(), 1U);
    CHECK_EQ(rules[0].id, std::string("conservar"));
    CHECK(!error.empty());
  }
}

TEST_CASE("reglas 24 h: dia completo explicito sobrevive escritura y lectura") {
  std::vector<Rule> rules;
  std::string error;
  CHECK(parse_window("\"from\":\"00:00\",\"to\":\"00:00\",\"all_day\":true", rules, error));
  if (rules.size() != 1) return;
  JsonDocument encoded;
  write_rules(encoded.to<JsonObject>(), rules);
  CHECK(encoded["rules"][0]["if"][0]["all_day"].is<bool>());
  CHECK(encoded["rules"][0]["if"][0]["all_day"].as<bool>());
  std::vector<Rule> again;
  CHECK(read_rules(encoded.as<JsonObjectConst>(), again, error));
  RulesEngine engine;
  engine.set_rules(again);
  RuleContext ctx;
  ctx.wall.valid = true;
  engine.evaluate(ctx);
  for (const int sec : {60, 3600, 12*3600, 86399}) {
    ctx.wall.sec_of_day = sec;
    ctx.now_ms = static_cast<uint32_t>(sec*1000);
    CHECK_EQ(engine.evaluate(ctx).size(), 1U);
  }
}

TEST_CASE("reglas 24 h: flag dia completo contradictorio no entra") {
  std::vector<Rule> rules;
  std::string error;
  CHECK(!parse_window("\"from\":\"08:00\",\"to\":\"10:00\",\"all_day\":true", rules, error));
  CHECK(!parse_window("\"from\":\"08:00\",\"to\":\"10:00\",\"all_day\":\"false\"", rules, error));
}

TEST_CASE("reglas 24 h: condicion interna igual sin confirmacion no activa todo el dia") {
  Rule r;
  r.id = "igual";
  r.trigger.kind = TriggerKind::INTERVAL;
  r.trigger.every_ms = 1000;
  Condition c;
  c.kind = ConditionKind::TIME_BETWEEN;
  c.from_min = c.to_min = 8*60;
  r.conditions = {c};
  RulesEngine engine;
  engine.set_rules({r});
  RuleContext ctx;
  ctx.wall.valid = true;
  ctx.wall.sec_of_day = 12*3600;
  engine.evaluate(ctx);
  ctx.now_ms = 1000;
  CHECK_EQ(engine.evaluate(ctx).size(), 0U);
}

TEST_CASE("reglas 24 h: ventana normal nocturna conserva extremos y cruce de medianoche") {
  std::vector<Rule> rules;
  std::string error;
  CHECK(parse_window("\"from\":\"22:00\",\"to\":\"02:00\"", rules, error));
  RulesEngine engine;
  engine.set_rules(rules);
  RuleContext ctx;
  ctx.wall.valid = true;
  engine.evaluate(ctx);
  int counter = 0;
  for (const auto &pair : {std::pair<int,size_t>{21*3600,0}, {22*3600,1}, {23*3600,1}, {1*3600,1}, {2*3600,0}}) {
    ctx.wall.sec_of_day = pair.first;
    ctx.now_ms = static_cast<uint32_t>(++counter*60000);
    CHECK_EQ(engine.evaluate(ctx).size(), pair.second);
  }
}

TEST_CASE("reglas 24 h: luz continua usa medianoche como ancla diaria sin evento fisico") {
  Light light;
  light.set_schedule({0,1440});
  RulesEngine engine;
  engine.set_rules({daily_rule(true,0)});
  CHECK_EQ(tick(engine,light,0,86399),0U);
  CHECK_EQ(tick(engine,light,1,0),1U);
  CHECK_EQ(tick(engine,light,1,1),0U);
  CHECK_EQ(tick(engine,light,1,86399),0U); // Salto grande prepara referencia, no ejecuta.
  CHECK_EQ(tick(engine,light,2,0),1U);
  WallTime wall;
  wall.valid = true;
  CHECK_EQ(light.seconds_until_on(wall,0),-1);
  CHECK_EQ(light.seconds_until_off(wall,0),-1);
  CHECK_EQ(light.seconds_since_on(wall,0),-1);
}

TEST_CASE("reglas 24 h: offset positivo de luz continua respeta ancla elegida") {
  Light light;
  light.set_schedule({6*60,1440});
  RulesEngine engine;
  engine.set_rules({daily_rule(true,60)});
  CHECK_EQ(tick(engine,light,0,7*3600-1),0U);
  CHECK_EQ(tick(engine,light,0,7*3600),1U);
  CHECK_EQ(tick(engine,light,0,7*3600+1),0U);
}

TEST_CASE("reglas 24 h: offset negativo de luz continua cruza fecha desde ancla elegida") {
  Light light;
  light.set_schedule({0,1440});
  RulesEngine engine;
  engine.set_rules({daily_rule(true,-60)});
  CHECK_EQ(tick(engine,light,0,23*3600-1),0U);
  CHECK_EQ(tick(engine,light,0,23*3600),1U);
  CHECK_EQ(tick(engine,light,0,23*3600+1),0U);
}

TEST_CASE("reglas 24 h: referencia continua no recupera atrasos ni repite por correccion de reloj") {
  Light light;
  light.set_schedule({6*60,1440});
  RulesEngine engine;
  engine.set_rules({daily_rule(true,0)});
  CHECK_EQ(tick(engine,light,0,6*3600),0U); // Arranque en la referencia no ejecuta.
  CHECK_EQ(tick(engine,light,0,6*3600-1),0U);
  CHECK_EQ(tick(engine,light,0,6*3600),1U);
  CHECK_EQ(tick(engine,light,0,6*3600-1),0U);
  CHECK_EQ(tick(engine,light,0,6*3600),0U);
  CHECK_EQ(tick(engine,light,1,5*3600),0U);
  CHECK_EQ(tick(engine,light,1,7*3600),0U);
  CHECK_EQ(tick(engine, light, 2, 6*3600-1, false, LightEvent::TURNED_OFF), 0U);
  CHECK_EQ(tick(engine,light,2,6*3600),0U);
  CHECK_EQ(tick(engine,light,2,6*3600+1),0U);
}

TEST_CASE("reglas 24 h: luz continua no inventa referencia de apagado") {
  Light light;
  light.set_schedule({0,1440});
  for (int offset : {-60,0,60}) {
    RulesEngine engine;
    engine.set_rules({daily_rule(false,offset)});
    CHECK_EQ(tick(engine,light,0,86399),0U);
    CHECK_EQ(tick(engine,light,1,0),0U);
    CHECK_EQ(tick(engine,light,1,3600),0U);
  }
}
