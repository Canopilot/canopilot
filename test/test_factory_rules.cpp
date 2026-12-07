#include <map>
#include <ArduinoJson.h>

#include "harness.h"
#include "config_json.h"
#include "configured_store.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;
using cptest::at;

namespace {
struct FactoryStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &value) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    value = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

std::string get(Master &m, const char *path) {
  return m.api("GET", path, "", "", at(12, 0), 0).body;
}

void confirm_power(Master &master, bool dim = true, bool lamps = true) {
  master.on_discovered(DriverKind::ESPHOME, "192.0.2.10", "cp-potencia", false, 0);
  JsonDocument doc;
  doc["id"] = "cp-potencia";
  doc["kind"] = "potencia";
  auto links = doc["links"].to<JsonArray>();
  if (dim) {
    auto link = links.add<JsonObject>();
    link["entity"] = "light/Luces dim"; link["key"] = "cp-potencia/luces_dim"; link["role"] = "luz";
  }
  if (lamps) {
    auto link = links.add<JsonObject>();
    link["entity"] = "switch/Lamparas"; link["key"] = "cp-potencia/lamparas";
  }
  std::string body;
  serializeJson(doc, body);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "", body, at(12, 0), 0).status, 200);
}

void confirm_sensor(Master &master) {
  master.on_discovered(DriverKind::ESPHOME, "192.0.2.11", "clima1", false, 0);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "",
      R"({"id":"clima1","kind":"clima","links":[{"entity":"sensor/Lux","key":"clima1/bh1750_23/lux"}]})",
      at(12, 0), 0).status, 200);
}

RoomConfig factory_room() {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  confirm_power(master);
  confirm_sensor(master);
  auto cfg = master.room().config();
  // Las de fábrica vienen desactivadas; estos tests miran su comportamiento una vez completadas y activadas.
  for (auto &rule : cfg.rules) rule.enabled = true;
  return cfg;
}

// Las reglas como quedan guardadas: GET /rules no muestra las plantillas a las que todavía les faltan salidas.
JsonDocument saved_rules(Master &master) {
  JsonDocument backup, doc;
  deserializeJson(backup, get(master, "/cp/api/backup"));
  doc.set(backup["config"]["rules"]);
  return doc;
}

JsonDocument rules_enabled(Master &master) {
  JsonDocument doc = saved_rules(master);
  doc.remove("factory_defaults");
  for (JsonObject rule : doc["rules"].as<JsonArray>()) rule["enabled"] = true;
  return doc;
}
}  // namespace

TEST_CASE("config de fabrica sin equipos: sin errores") {
  FactoryStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK(master.config_errors().empty());
  CHECK(master.room().rules().rules().empty());
  master.tick(at(9, 55), 0);
  CHECK(master.take_outbox().empty());
  CHECK(master.room().alerts().active().empty());
  JsonDocument status;
  CHECK(!deserializeJson(status, get(master, "/cp/api/state")));
  CHECK(status["config_errors"].is<JsonArrayConst>());
  CHECK_EQ(status["config_errors"].size(), 0U);
}

TEST_CASE("reglas de fabrica: esperan dependencias y se activan al confirmar, tambien tras reinicio") {
  for (const bool bundle : {false, true}) {
    FactoryStore store;
    Master initial(&store, nullptr, nullptr);
    initial.begin();
    if (bundle) store.data["config"] = get(initial, "/cp/api/backup");
    else {
      CHECK_EQ(initial.api("POST", "/cp/api/rules/enable", "",
          R"({"id":"fuga-de-luz","on":true})", at(12, 0), 0).status, 400);
      serializeJson(saved_rules(initial), store.data["rules"]);
    }
    Master master(&store, nullptr, nullptr);
    master.begin();
    CHECK(master.config_errors().empty());
    CHECK(master.room().rules().rules().empty());
    CHECK_EQ(get(master, "/cp/api/rules"), get(initial, "/cp/api/rules"));
    confirm_power(master);
    CHECK_EQ(master.room().rules().rules().size(), 1U);  // falta el sensor de Fuga de luz
    confirm_power(master, true, false);
    CHECK(master.room().rules().rules().empty());
    confirm_sensor(master);
    CHECK(master.room().rules().rules().empty());
    confirm_power(master, false, true);
    CHECK_EQ(master.room().rules().rules().size(), 1U);
    if (!master.room().rules().rules().empty())
      CHECK_EQ(master.room().rules().rules()[0].id, std::string("lamparas-antes-del-dia"));
    confirm_power(master);
    CHECK_EQ(master.room().rules().rules().size(), 2U);
    CHECK(master.config_errors().empty());
    Master reboot(&store, nullptr, nullptr);
    reboot.begin();
    CHECK(reboot.config_errors().empty());
    CHECK_EQ(reboot.room().rules().rules().size(), 2U);
  }
}

TEST_CASE("reglas de fabrica: vienen desactivadas y guardarlas incompletas no falla") {
  FactoryStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  JsonDocument doc = saved_rules(master);
  CHECK_EQ(doc["rules"].size(), 2U);
  for (JsonObject rule : doc["rules"].as<JsonArray>()) CHECK(rule["enabled"].as<bool>() == false);
  // Sin equipos GET no las lista (plantillas ocultas), pero siguen guardadas.
  JsonDocument listed;
  CHECK(!deserializeJson(listed, get(master, "/cp/api/rules")));
  CHECK_EQ(listed["rules"].size(), 0U);
  // Sin equipos: guardar las plantillas desactivadas es válido.
  std::string saved;
  serializeJson(doc, saved);
  CHECK_EQ(master.api("POST", "/cp/api/rules", "", saved, at(12, 0), 0).status, 200);
  CHECK(master.config_errors().empty());
  // Una regla propia correcta se guarda junto a una plantilla desactivada incompleta.
  confirm_power(master);
  JsonDocument mine;
  CHECK(!deserializeJson(mine, get(master, "/cp/api/rules")));
  CHECK_EQ(mine["rules"].size(), 1U);  // Lámparas antes del día ya tiene su salida; Fuga de luz espera el sensor
  auto own = mine["rules"].add<JsonObject>();
  own["id"] = "humedad-alta"; own["name"] = "Humedad alta"; own["enabled"] = true;
  own["when"]["kind"] = "light"; own["when"]["light"] = "on";
  auto act = own["do"].add<JsonObject>();
  act["kind"] = "switch"; act["output"] = "cp-potencia/lamparas"; act["on"] = true;
  std::string body;
  serializeJson(mine, body);
  CHECK_EQ(master.api("POST", "/cp/api/rules", "", body, at(12, 0), 0).status, 200);
  CHECK(master.config_errors().empty());
  CHECK_EQ(saved_rules(master)["rules"].size(), 3U);  // la plantilla oculta sigue guardada junto a las dos visibles
  // Activar la incompleta sigue siendo error, y no toca lo guardado.
  CHECK_EQ(master.api("POST", "/cp/api/rules/enable", "", R"({"id":"fuga-de-luz","on":true})", at(12, 0), 0).status, 400);
  mine["rules"][1]["do"][0]["output"] = "cp-potencia/ausente";
  serializeJson(mine, body);
  CHECK_EQ(master.api("POST", "/cp/api/rules", "", body, at(12, 0), 0).status, 400);
}

TEST_CASE("reglas propias: mismos destinos ausentes siguen siendo error") {
  FactoryStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  JsonDocument doc = rules_enabled(master);
  std::string rules;
  serializeJson(doc, rules);
  CHECK_EQ(master.api("POST", "/cp/api/rules", "", rules, at(12, 0), 0).status, 400);
  serializeJson(doc, store.data["rules"]);
  Master user(&store, nullptr, nullptr);
  user.begin();
  CHECK_EQ(user.config_errors().size(), 4U);  // sensor de luz y tres salidas ausentes
  confirm_power(master);
  confirm_sensor(master);
  CHECK_EQ(master.api("POST", "/cp/api/rules", "", rules, at(12, 0), 0).status, 200);
  CHECK(!deserializeJson(doc, get(master, "/cp/api/rules")));
  CHECK(doc["factory_defaults"].isUnbound());
  confirm_power(master, true, false);
  Master edited(&store, nullptr, nullptr);
  edited.begin();
  // Las dos reglas propias referenciaban Lámparas: al quitarla quedan en revisión y desactivadas, y una
  // desactivada no se valida al arrancar.
  CHECK_EQ(edited.config_errors().size(), 0U);
  CHECK(!deserializeJson(doc, get(edited, "/cp/api/rules")));
  for (JsonObject r : doc["rules"].as<JsonArray>()) {
    CHECK(r["review"] == true);
    CHECK(r["enabled"] == false);
  }
}

TEST_CASE("reglas de fabrica: activas, canales y valores de puesta en marcha") {
  FactoryStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  confirm_power(master);
  confirm_sensor(master);
  const auto &rules = master.room().rules().rules();
  CHECK_EQ(rules.size(), 2U);
  if (rules.size() != 2U) return;
  const auto &leak = rules.at(0);
  CHECK_EQ(leak.name, std::string("Fuga de luz"));
  CHECK(!leak.enabled);
  CHECK(leak.trigger.kind == TriggerKind::SENSOR);
  CHECK_EQ(leak.trigger.key, std::string("clima1/bh1750_23/lux"));
  CHECK(leak.trigger.compare == Compare::ABOVE);
  CHECK_EQ(leak.trigger.value, 1000.0f);
  CHECK(leak.trigger.sustain_ramp);
  CHECK_EQ(leak.conditions.size(), 1U);
  CHECK(leak.conditions[0].kind == ConditionKind::DEVICE);
  CHECK_EQ(leak.conditions[0].output, std::string("cp-potencia/luces_dim"));
  CHECK(!leak.conditions[0].on);
  CHECK_EQ(leak.actions.size(), 2U);
  CHECK(leak.actions[0].kind == ActionKind::SWITCH);
  CHECK_EQ(leak.actions[0].output, std::string("cp-potencia/lamparas"));
  CHECK(!leak.actions[0].on);
  CHECK_EQ(leak.actions[0].duration_ms, 0U);
  CHECK(leak.actions[1].kind == ActionKind::NOTIFY);
  CHECK_EQ(leak.actions[1].text, std::string("Fuga de luz: corté las lámparas"));
  const auto &before = rules.at(1);
  CHECK_EQ(before.name, std::string("Lámparas antes del día"));
  CHECK(!before.enabled);
  CHECK(before.trigger.kind == TriggerKind::LIGHT);
  CHECK(before.trigger.light_on);
  CHECK_EQ(before.trigger.offset_min, -5);
  CHECK(before.conditions.empty());
  CHECK_EQ(before.actions.size(), 1U);
  CHECK(before.actions[0].kind == ActionKind::SWITCH);
  CHECK_EQ(before.actions[0].output, leak.actions[0].output);
  CHECK(before.actions[0].on);
  CHECK_EQ(before.actions[0].duration_ms, 0U);
  JsonDocument listed, backup;
  CHECK(!deserializeJson(listed, get(master, "/cp/api/rules")));
  CHECK(!deserializeJson(backup, get(master, "/cp/api/backup")));
  CHECK_EQ(listed["rules"].size(), 2U);
  CHECK(backup["config"]["rules"] == listed.as<JsonVariantConst>());
}

TEST_CASE("reglas de fabrica: config vieja vacia y reglas propias sobreviven sin perder secciones") {
  for (const std::string &saved : {std::string(R"({"rules":[]})"),
      std::string(R"({"rules":[{"id":"propia","name":"Mi aviso","enabled":false,"when":{"kind":"light","light":"off"},"do":[{"kind":"notify","text":"guardado"}]}]})")}) {
    FactoryStore store;
    store.data["rules"] = saved;
    RoomSettings room;
    room.id = "otra";
    room.leaf_offset_c = -2.0f;
    JsonDocument room_json;
    write_room_settings(room_json.to<JsonObject>(), room);
    serializeJson(room_json, store.data["room"]);
    Master old(&store, nullptr, nullptr);
    old.begin();
    CHECK_EQ(old.room().config().id, std::string("otra"));
    CHECK_EQ(old.room().config().leaf_offset_c, -2.0f);
    CHECK_EQ(store.data["rules"], saved);
    const auto loaded = get(old, "/cp/api/rules");
    const auto &rules = old.room().rules().rules();
    CHECK_EQ(rules.size(), saved == R"({"rules":[]})" ? 0U : 1U);
    if (!rules.empty()) {
      CHECK_EQ(rules[0].id, std::string("propia"));
      CHECK_EQ(rules[0].name, std::string("Mi aviso"));
      CHECK(!rules[0].enabled);
      CHECK(rules[0].trigger.kind == TriggerKind::LIGHT);
      CHECK(!rules[0].trigger.light_on);
      CHECK_EQ(rules[0].actions.size(), 1U);
      if (!rules[0].actions.empty())
        CHECK_EQ(rules[0].actions[0].text, std::string("guardado"));
    }
    const auto bundle = get(old, "/cp/api/backup");
    FactoryStore restored;
    restored.data["config"] = bundle;
    Master reboot(&restored, nullptr, nullptr);
    reboot.begin();
    CHECK_EQ(get(reboot, "/cp/api/backup"), bundle);
    CHECK_EQ(get(reboot, "/cp/api/rules"), loaded);
  }
}

TEST_CASE("reglas de fabrica: fuga corta y avisa tras la rampa, sin cortar dim prendido") {
  for (const uint32_t ramp : {60U, 300U}) {
    for (const bool dim_on : {false, true}) {
      cptest::Sim sim;
      auto cfg = factory_room();
      cfg.sin_apagado_sin_dueno.insert("cp-potencia/lamparas");
      sim.room.configure(cfg);
      sim.room.set_light_ramp_s(ramp);
      float lux = 500.0f;
      sim.each_second = [&](cptest::Sim &s) {
        s.room.on_sensor("clima1/bh1750_23/lux", lux, s.ms());
        s.room.on_device_state("cp-potencia/luces_dim", dim_on, s.wall(), s.ms());
        s.room.on_device_state("cp-potencia/lamparas", true, s.wall(), s.ms());
      };
      const int64_t start = 23 * cptest::H;
      sim.start_at(start);
      lux = 1500.0f;
      const int64_t sustain = ramp == 60 ? 120 : 360;
      sim.run_until(start + sustain);
      CHECK(sim.io.to("cp-potencia/lamparas").empty());
      CHECK(sim.notifier.texts.empty());
      sim.run_until(start + sustain + 1);
      const auto commands = sim.io.to("cp-potencia/lamparas");
      CHECK_EQ(commands.size(), dim_on ? 0U : 1U);
      CHECK_EQ(sim.notifier.texts.size(), dim_on ? 0U : 1U);
      if (!dim_on && !commands.empty() && !sim.notifier.texts.empty()) {
        CHECK(!commands.at(0).on);
        CHECK_EQ(sim.notifier.texts.at(0), std::string("Fuga de luz: corté las lámparas"));
      }
    }
  }
}

TEST_CASE("reglas de fabrica: lamparas prenden cinco minutos antes del dia") {
  cptest::Sim sim;
  sim.room.configure(factory_room());
  auto phases = sim.room.phases();
  Phase phase = phases.active();
  phase.lights_on_minute = 10 * 60;
  phase.light_minutes = 18 * 60;
  CHECK(phases.upsert(phase));
  sim.room.set_phases(phases);
  sim.start_at(9 * cptest::H + 54 * cptest::M);
  sim.run_until(9 * cptest::H + 55 * cptest::M - 1);
  CHECK(sim.io.to("cp-potencia/lamparas").empty());
  sim.run_until(10 * cptest::H);
  const auto commands = sim.io.to("cp-potencia/lamparas");
  CHECK_EQ(commands.size(), 1U);
  if (!commands.empty()) CHECK(commands[0].on);
  CHECK_EQ(sim.when("cp-potencia/lamparas", true), 9 * cptest::H + 55 * cptest::M);
}
