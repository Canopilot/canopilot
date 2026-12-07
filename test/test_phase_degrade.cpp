#include <ArduinoJson.h>
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
struct MemoryStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

WallTime at(int day, int hour, int minute = 0) {
  WallTime wall{true, 0, hour * 3600 + minute * 60, 0};
  parse_phase_date("2026-10-01", wall.day);
  wall.day += day;
  wall.epoch_s = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day;
  return wall;
}
JsonDocument get(Master &m, const WallTime &wall) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/phases", "", "", wall, 0).body));
  return doc;
}
int post(Master &m, const WallTime &wall, const JsonDocument &doc) {
  std::string body;
  serializeJson(doc, body);
  return m.api("POST", "/cp/api/phases", "", body, wall, 0).status;
}
JsonDocument ramp(Master &m, int duration = 5, int light_minutes = 720) {
  auto doc = get(m, at(0, 9));
  auto p = doc["phases"][0];
  p["started_on"] = "2026-10-01";
  p["duration_days"] = duration;
  p["light_minutes"] = light_minutes;
  p["day"]["temp"] = 25.2;
  p["day"]["vpd"] = 1.12;
  p["day"]["final"]["temp"] = 23.1;
  p["day"]["final"]["vpd"] = 1.53;
  p["night"].clear();
  p["night"]["temp"] = 20.2;
  p["night"]["rh"] = 60.2;
  p["night"]["final"]["rh"] = 69.3;
  CHECK_EQ(post(m, at(0, 9), doc), 200);
  return doc;
}
void target(Master &m, const WallTime &wall, const char *period, const char *field, double want) {
  const auto doc = get(m, wall);
  const auto value = doc["today"][period][field];
  CHECK(value.is<float>());
  CHECK_NEAR(value.as<float>(), want, 0.0001);
}
}

TEST_CASE("degrade: fase vieja, final opcional y duracion opcional conservan el inicio") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  target(m, at(3, 9), "day", "temp", 25);
  auto doc = ramp(m);
  target(m, at(3, 9), "night", "temp", 20.2);
  doc["phases"][0]["duration_days"] = nullptr;
  CHECK_EQ(post(m, at(0, 9), doc), 200);
  target(m, at(3, 9), "day", "temp", 25.2);
}

TEST_CASE("degrade: dia y noche redondean solo intermedios, mantienen extremos y no avanzan de fase") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  ramp(m);
  target(m, at(0, 9), "day", "temp", 25.2);
  target(m, at(1, 5, 59), "day", "temp", 25.2);
  target(m, at(1, 6), "day", "temp", 24.5);
  target(m, at(1, 6), "day", "vpd", 1.2);
  target(m, at(2, 1), "night", "rh", 62);
  target(m, at(2, 20), "night", "rh", 65);
  target(m, at(4, 6), "day", "temp", 23.1);
  target(m, at(8, 6), "night", "rh", 69.3);
  m.tick(at(8, 6), 1000);
  CHECK_EQ(get(m, at(8, 6))["active"].as<std::string>(), "vege");
}

TEST_CASE("degrade: medianoche sin flanco y un dia usa el final") {
  for (const int light_minutes : {0, 1440}) {
    Master m(nullptr, nullptr, nullptr);
    m.begin();
    ramp(m, 5, light_minutes);
    target(m, at(0, 23, 59), "day", "temp", 25.2);
    target(m, at(1, 0), "day", "temp", 24.5);
  }
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  ramp(m, 1);
  target(m, at(0, 9), "day", "temp", 23.1);
}

TEST_CASE("degrade: editar final o duracion ancla hoy y sobrevive un reinicio") {
  MemoryStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  ramp(m);
  auto doc = get(m, at(2, 9));
  doc["phases"][0]["day"]["final"]["temp"] = 21.1;
  CHECK_EQ(post(m, at(2, 9), doc), 200);
  target(m, at(2, 18), "day", "temp", 24);
  target(m, at(3, 9), "day", "temp", 22.5);
  doc = get(m, at(3, 9));
  doc["phases"][0]["duration_days"] = 6;
  CHECK_EQ(post(m, at(3, 9), doc), 200);
  Master reboot(&store, nullptr, nullptr);
  reboot.begin();
  target(reboot, at(3, 22), "day", "temp", 22.5);
  target(reboot, at(4, 6), "day", "temp", 22);
  target(reboot, at(5, 6), "day", "temp", 21.1);
}

TEST_CASE("degrade: el modo es persistente y el preset se crea una sola vez sin activar") {
  MemoryStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const auto wall = at(0, 9);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"secado"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", R"({"advanced":true})", wall, 0).status, 200);
  CHECK_EQ(get(m, wall)["phases"][2]["name"].as<std::string>(), "Flora tardía");
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", R"({"advanced":false})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", R"({"advanced":true})", wall, 0).status, 200);
  Master reboot(&store, nullptr, nullptr);
  reboot.begin();
  const auto doc = get(reboot, wall);
  CHECK(doc["advanced"].as<bool>());
  CHECK_EQ(doc["active"].as<std::string>(), "secado");
  CHECK_EQ(doc["phases"].size(), 4U);
  CHECK_EQ(doc["phases"][2]["name"].as<std::string>(), "Flora tardía");
  CHECK_NEAR(doc["phases"][2]["day"]["temp"].as<float>(), 24, 0.0001);

  Master otra(nullptr, nullptr, nullptr);
  otra.begin();
  auto sin_flora = get(otra, wall);
  sin_flora["phases"].as<JsonArray>().remove(1);
  CHECK_EQ(post(otra, wall, sin_flora), 200);
  CHECK_EQ(otra.api("POST", "/cp/api/phases", "", R"({"advanced":true})", wall, 0).status, 200);
  const auto final = get(otra, wall);
  CHECK_EQ(final["phases"].size(), 3U);
  CHECK_EQ(final["phases"][2]["name"].as<std::string>(), "Flora tardía");
}

TEST_CASE("degrade: Ambiente sin objetivo propio recibe el objetivo actual de la fase") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  ramp(m);
  const auto wall = at(2, 9);
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.21", "fixture"));
  CHECK(m.registry().confirm("fixture", "fixture", "cuarto", "clima", {{"sensor/Temperatura", "fixture/temp", ""}}));
  const auto r = m.api("POST", "/cp/api/controllers", "",
      R"({"controllers":[{"id":"t","variable":"temp","source":{"op":"single","points":["fixture"]},"band":2,"outputs":[{"role":"extractor","direction":"lowers"}]}]})",
      wall, 0);
  CHECK_EQ(r.status, 200);
  m.tick(wall, 1000);
  JsonDocument state;
  CHECK(!deserializeJson(state, m.api("GET", "/cp/api/state", "", "", wall, 1000).body));
  CHECK_NEAR(state["controllers"][0]["target"].as<float>(), 24, 0.0001);
  CHECK_NEAR(state["aire"]["target"].as<float>(), 24, 0.0001);
}

TEST_CASE("degrade: Gráficos conserva el contexto de un VPD intermedio redondeado a cero") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  auto doc = ramp(m, 3);
  doc["phases"][0]["day"]["vpd"] = 0.01;
  doc["phases"][0]["day"]["final"]["vpd"] = 0.02;
  CHECK_EQ(post(m, at(0, 9), doc), 200);
  const auto wall = at(1, 9);
  m.tick(wall, 1000);
  const auto r = m.api("GET", "/cp/api/history", "keys=clima/vpd&hours=6&stats=1", "", wall, 1000);
  CHECK_EQ(r.status, 200);
  JsonDocument history;
  CHECK(!deserializeJson(history, r.body));
  CHECK(history["contexts"].size() > 0);
  const auto context = history["contexts"][history["contexts"].size() - 1];
  CHECK_EQ(context["at"].as<int64_t>(), wall.epoch_s);
  CHECK(context["phase"]["day"]["vpd"].is<float>());
  CHECK_NEAR(context["phase"]["day"]["vpd"].as<float>(), 0, 0.0001);
}

TEST_CASE("degrade: un VPD a medio paso redondea al próximo múltiplo") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  auto doc = ramp(m, 3);
  doc["phases"][0]["day"]["vpd"] = 1.0;
  doc["phases"][0]["day"]["final"]["vpd"] = 1.05;
  CHECK_EQ(post(m, at(0, 9), doc), 200);
  target(m, at(1, 9), "day", "vpd", 1.05);
}

TEST_CASE("degrade v2: borrar el final o N quita el ancla y rige el inicio visible") {
  for (const bool clear_duration : {false, true}) {
    MemoryStore store;
    Master m(&store, nullptr, nullptr);
    m.begin();
    ramp(m);
    auto doc = get(m, at(2, 9));
    doc["phases"][0]["day"]["final"]["temp"] = 21.1;
    CHECK_EQ(post(m, at(2, 9), doc), 200);
    target(m, at(2, 9), "day", "temp", 24);
    doc = get(m, at(2, 9));
    if (clear_duration) doc["phases"][0]["duration_days"] = nullptr;
    else doc["phases"][0]["day"]["final"]["temp"] = nullptr;
    CHECK_EQ(post(m, at(2, 9), doc), 200);
    CHECK(!m.room().phases().active().day_ramp.temp.anchor);
    target(m, at(2, 9), "day", "temp", 25.2);
    Master reboot(&store, nullptr, nullptr);
    reboot.begin();
    target(reboot, at(3, 9), "day", "temp", 25.2);
  }
}

TEST_CASE("degrade v2: un cliente viejo omite los finales y N sin borrar la rampa") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  ramp(m);
  auto doc = get(m, at(2, 9));
  auto p = doc["phases"][0];
  p.remove("duration_days");
  p["day"].remove("final");
  p["night"].remove("final");
  p["light_minutes"] = 660;
  CHECK_EQ(post(m, at(2, 9), doc), 200);
  doc = get(m, at(2, 9));
  CHECK_EQ(doc["phases"][0]["light_minutes"].as<int>(), 660);
  CHECK_EQ(doc["phases"][0]["duration_days"].as<int>(), 5);
  target(m, at(2, 9), "day", "temp", 24);
  target(m, at(4, 9), "night", "rh", 69.3);
  doc["phases"][0]["day"]["final"]["temp"] = nullptr;
  CHECK_EQ(post(m, at(2, 9), doc), 200);
  target(m, at(4, 9), "day", "temp", 25.2);
  target(m, at(4, 9), "day", "vpd", 1.53);
}

TEST_CASE("degrade v2: perder la hora conserva el último día conocido") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  ramp(m);
  target(m, at(2, 9), "day", "temp", 24);
  m.tick(WallTime{}, 1000);
  target(m, WallTime{}, "day", "temp", 24);
  target(m, WallTime{}, "night", "rh", 65);
  target(m, at(3, 9), "day", "temp", 23.5);
}

TEST_CASE("degrade v2: con lux el escalón espera el encendido, incluso tras medianoche o lux vencido") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  ramp(m);
  RoomConfig config;
  config.light_mode = LightMode::SENSOR;
  config.light_sensor_key = "fixture/lux";
  config.light_thresholds = {100, 50};
  m.room().configure(config);
  uint32_t ms = 0;
  const auto sample = [&](const WallTime &wall, float lux) {
    ms += 1000;
    m.room().on_sensor("fixture/lux", lux, ms);
    m.tick(wall, ms);
  };
  sample(at(0, 22), 500);
  target(m, at(0, 22), "day", "temp", 25.2);
  sample(at(1, 7), 500);
  target(m, at(1, 7), "day", "temp", 25.2);
  ms += 20 * 60 * 1000;
  m.tick(at(1, 8), ms);
  sample(at(1, 8, 30), 75);
  sample(at(1, 9), 500);
  target(m, at(1, 9), "day", "temp", 25.2);
  sample(at(1, 10), 0);
  target(m, at(1, 10), "night", "rh", 60.2);
  sample(at(1, 11), 500);
  target(m, at(1, 11), "day", "temp", 24.5);
  sample(at(1, 23), 0);
  target(m, at(2, 8), "night", "rh", 62);
}

TEST_CASE("degrade v2: una regla de objetivo parcial deja viva la rampa de la otra franja") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  auto doc = ramp(m);
  doc["phases"][0]["night"]["final"]["temp"] = 24;
  CHECK_EQ(post(m, at(0, 9), doc), 200);
  RoomConfig config;
  ControllerConfig c;
  c.id = "temp";
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"fixture"}};
  c.band = 1;
  config.controllers = {c};
  Rule r;
  r.id = "cambio";
  r.trigger.kind = TriggerKind::TIME_OF_DAY;
  r.trigger.minute_of_day = 9 * 60;
  Action a;
  a.kind = ActionKind::SET_TARGET;
  a.controller = c.id;
  a.day = 26;
  r.actions = {a};
  config.rules = {r};
  m.room().configure(config);
  m.tick(at(2, 8, 59), 1000);
  m.tick(at(2, 9), 2000);
  CHECK_NEAR(m.room().controller_steps()[0].target, 26, 0.001);
  m.tick(at(3, 1), 3000);
  CHECK_NEAR(m.room().controller_steps()[0].target, 22, 0.001);
  m.tick(at(4, 1), 4000);
  CHECK_NEAR(m.room().controller_steps()[0].target, 23, 0.001);
}

TEST_CASE("degrade v2: el choque de ambientes contempla inicio, final y anclas") {
  Phase phase = default_phases()[0];
  phase.duration_days = 5;
  ControllerConfig heat, cool;
  heat.id = "calor";
  heat.variable = Variable::TEMP;
  heat.band = 1;
  heat.outputs = {{"calefactor", Direction::RAISES}};
  cool = heat;
  cool.id = "frío";
  cool.outputs = {{"aire", Direction::LOWERS}};
  cool.targets = {{phase.name, {26, 23}}};
  CHECK(controllers_clash({heat, cool}, {phase}).empty());
  phase.day_ramp.temp.final = 27;
  CHECK(!controllers_clash({heat, cool}, {phase}).empty());
  phase.day_ramp.temp.final = 25.5;
  phase.day_ramp.temp.anchor = RampAnchor{2, 27};
  CHECK(!controllers_clash({heat, cool}, {phase}).empty());
  phase.day_ramp.temp.anchor.reset();
  phase.day.temp_c = 27;
  phase.duration_days = 1;
  CHECK(!controllers_clash({heat, cool}, {phase}).empty());
  phase.duration_days = 5;
  phase.day.temp_c = 24.8f;
  phase.day_ramp.temp.final = 24.9f;
  cool.targets[0].target.day = 24.95f;
  CHECK(!controllers_clash({heat, cool}, {phase}).empty());  // un intermedio redondea a 25
}
