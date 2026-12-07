#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
namespace {
struct ExtendStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value; return true;
  }
};
JsonDocument json(const ApiResponse &response) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  return doc;
}
ApiResponse post(Master &m, const std::string &path, const std::string &body, uint32_t ms = 0,
                 const WallTime &wall = cptest::at(10, 0)) {
  return m.api("POST", "/cp/api/" + path, "", body, wall, ms);
}
JsonDocument state(Master &m, uint32_t ms = 0, const WallTime &wall = cptest::at(10, 0)) {
  return json(m.api("GET", "/cp/api/state", "", "", wall, ms));
}
// Un climate/ con rol aire es de la página Aire y al vencer el manual vuelve a ella (eso lo
// cubre test_aire_climate), no a OFF. Estos casos prueban extender el plazo de un manual sobre un climate/, así que lo
// atan sin rol: el vencimiento sigue apagándolo.
void aire(Master &m) {
  CHECK_EQ(post(m, "devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"climate/Aire","key":"p/aire","protection":false}]})").status, 200);
  m.take_outbox();
}
// El manual sólo acepta salidas de un equipo confirmado. Estos casos usan p/out y p/co2 como interruptores.
void salidas(Master &m) {
  CHECK_EQ(post(m, "devices/add", R"({"id":"s","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"s","kind":"potencia","links":[{"entity":"switch/Out","key":"p/out"},{"entity":"switch/Co2","key":"p/co2"}]})").status, 200);
  m.take_outbox();
}
}

TEST_CASE("extend: AC deadline grows without changing or resending the accepted command") {
  Master m(nullptr, nullptr, nullptr); m.begin(); aire(m);
  // Los sondeos de estado no cuentan como reenvios de la orden aceptada.
  const auto take_commands = [&m]() {
    std::vector<HttpRequest> commands;
    for (const auto &request : m.take_outbox())
      if (request.purpose == HttpRequest::Purpose::COMMAND) commands.push_back(request);
    return commands;
  };
  CHECK(state(m)["outputs"][0]["manual_cmd"].isNull());
  CHECK_EQ(post(m, "manual", R"({"output":"p/aire","on":true,"mode":"cool","temp":23.5,"minutes":30})").status, 200);
  m.tick(cptest::at(10, 0), 0);
  auto sent = take_commands();
  CHECK_EQ(sent.size(), 1U);
  CHECK(sent[0].path == "/climate/Aire/set?mode=COOL&target_temperature=24");
  auto response = post(m, "manual/extend", R"({"key":"p/aire","minutes":15,"on":false,"mode":"heat","temp":30})", 60000);
  CHECK_EQ(response.status, 200);
  auto extended = json(response);
  CHECK(extended["ok"] == true);
  CHECK(extended["key"] == "p/aire");
  CHECK_EQ(extended["manual_remaining_s"].as<int>(), 2640);
  CHECK_EQ(extended["manual_until_s"].as<int64_t>(), cptest::at(10, 0).epoch_s + 2640);
  auto s = state(m, 60000);
  CHECK_EQ(s["outputs"][0]["manual_remaining_s"].as<int>(), 2640);
  CHECK_EQ(s["outputs"][0]["manual_until_s"].as<int64_t>(), extended["manual_until_s"].as<int64_t>());
  CHECK_EQ(s["outputs"][0]["since_s"].as<int>(), 60);
  CHECK(s["outputs"][0]["manual_cmd"]["on"] == true);
  CHECK(s["outputs"][0]["manual_cmd"]["mode"] == "cool");
  CHECK_EQ(s["outputs"][0]["manual_cmd"]["temp"].as<float>(), 23.5f);
  CHECK(s["outputs"][0]["manual_cmd"]["minutes"].isUnbound());
  CHECK(s["outputs"][0]["manual_cmd"]["level"].isUnbound());
  m.tick(cptest::at(10, 1), 60000);
  CHECK(take_commands().empty());
  m.tick(cptest::at(10, 44), 2640000);
  CHECK(state(m, 2640000)["outputs"][0]["manual"] == true);
  m.tick(cptest::at(10, 45), 2700000);
  CHECK(state(m, 2700000)["outputs"][0]["manual_cmd"].isNull());
  sent = take_commands();
  CHECK_EQ(sent.size(), 1U);
  CHECK(sent[0].path == "/climate/Aire/set?mode=OFF");
}

TEST_CASE("extend: absent, indefinite, released and expired manuals return 409") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  const auto extend = [&]() { return post(m, "manual/extend", R"({"key":"p/out","minutes":15})", 60000); };
  auto r = extend();
  CHECK_EQ(r.status, 409);
  CHECK(json(r)["error"] == "no hay manual temporizado activo");
  CHECK_EQ(post(m, "manual", R"({"output":"p/out","on":false})").status, 200);
  CHECK_EQ(extend().status, 409);
  CHECK(state(m)["outputs"][0]["manual_cmd"]["on"] == false);
  CHECK_EQ(post(m, "manual", R"({"output":"p/out","on":true,"minutes":1})").status, 200);
  CHECK_EQ(extend().status, 409); // deadline elapsed, even before expire's tick
  CHECK_EQ(post(m, "auto", R"({"output":"p/out"})").status, 200);
  CHECK_EQ(extend().status, 409);
  CHECK(state(m)["outputs"][0]["manual_cmd"].isNull());
}

TEST_CASE("extend: minute validation, zero, fractional duration, no clock and millis wrap") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  const uint32_t start = UINT32_MAX - 499;
  CHECK_EQ(post(m, "manual", R"({"output":"p/out","on":false,"minutes":1,"level":35})", start).status, 200);
  for (const auto &body : {R"({"key":"p/out"})", R"({"key":"p/out","minutes":null})",
       R"({"key":"p/out","minutes":true})", R"({"key":"p/out","minutes":"15"})",
       R"({"key":"p/out","minutes":-1})", R"({"key":"p/out","minutes":10081})",
       R"({"key":"p/out","minutes":1e30})", R"({"key":"p/out","minutes":0.000001})"}) {
    CHECK_EQ(post(m, "manual/extend", body, 500).status, 400);
    CHECK_EQ(state(m, 500)["outputs"][0]["manual_remaining_s"].as<int>(), 59);
  }
  CHECK_EQ(post(m, "manual/extend", R"({"minutes":15})", 500).status, 400);
  auto r = post(m, "manual/extend", R"({"key":"p/out","minutes":0})", 500, cptest::no_time());
  CHECK_EQ(r.status, 200);
  CHECK(json(r)["manual_until_s"].isNull());
  CHECK_EQ(json(r)["manual_remaining_s"].as<int>(), 59);
  r = post(m, "manual/extend", R"({"key":"p/out","minutes":0.5})", 500, cptest::no_time());
  CHECK_EQ(r.status, 200);
  CHECK_EQ(json(r)["manual_remaining_s"].as<int>(), 89);
  CHECK_EQ(state(m, 500)["outputs"][0]["manual_cmd"]["level"].as<int>(), 35);
  CHECK(state(m, 500)["outputs"][0]["manual_cmd"]["on"] == false);
  CHECK_EQ(post(m, "manual/extend", R"({"key":"p/out","minutes":10080})", 500).status, 200);
}

TEST_CASE("extend: shortcut cannot revive a cleared ON manual but can extend an OFF manual") {
  ExtendStore store; Master m(&store, nullptr, nullptr); m.begin(); salidas(m);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":1})").status, 200);
  CHECK_EQ(post(m, "shortcuts", R"({"shortcuts":[{"id":"presencia","name":"Estoy en el cuarto","minutes":5,"actions":[{"target":"co2","do":"off"}]}]})").status, 200);
  CHECK_EQ(post(m, "shortcut", R"({"id":"presencia"})").status, 200);
  auto r = post(m, "manual/extend", R"({"key":"p/co2","minutes":15})");
  CHECK_EQ(r.status, 409);
  CHECK(state(m)["outputs"][0]["manual_cmd"].isNull());
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":30})").status, 409);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":false,"minutes":30})").status, 200);
  r = post(m, "manual/extend", R"({"key":"p/co2","minutes":15})");
  CHECK_EQ(r.status, 200);
  CHECK_EQ(json(r)["manual_remaining_s"].as<int>(), 2700);
  CHECK(state(m)["outputs"][0]["manual_cmd"]["on"] == false);
  CHECK_EQ(state(m)["outputs"][0]["manual_remaining_s"].as<int>(), 2700);
  m.tick(cptest::at(10, 5), 300000);
  CHECK(state(m, 300000, cptest::at(10, 5))["outputs"][0]["manual_cmd"]["on"] == false);
}

TEST_CASE("extend: CO2 interlocks still close gas after extending a manual") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  RoomConfig cfg; cfg.light_mode = LightMode::SENSOR; cfg.light_sensor_key = "p/lux";
  cfg.roles["co2_valvula"] = {"p/co2"}; cfg.roles["extractor"] = {"p/extractor"};
  m.room().configure(cfg);
  m.room().on_sensor("p/lux", 2000, 0);
  m.room().on_sensor("clima/co2", 800, 0);  // sin lectura de CO2 el gas no abre
  m.room().on_device_state("p/extractor", false, cptest::at(10, 0), 0);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":1})").status, 200);
  m.tick(cptest::at(10, 0), 0);
  CHECK(state(m)["outputs"][0]["on"] == true);
  CHECK_EQ(post(m, "manual/extend", R"({"key":"p/co2","minutes":2})", 1000).status, 200);
  m.room().on_device_state("p/extractor", true, cptest::at(10, 0, 1), 1000);
  m.tick(cptest::at(10, 0, 1), 1000);
  auto s = state(m, 1000);
  CHECK(s["outputs"][0]["on"] == false);
  CHECK(s["outputs"][0]["manual_cmd"]["on"] == true);
  CHECK_EQ(s["outputs"][0]["manual_remaining_s"].as<int>(), 179);
}

TEST_CASE("manual CO2: ON exige plazo de 1 a 5 min; OFF sigue sin plazo") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  auto r = post(m, "manual", R"({"output":"p/co2","on":true})");
  CHECK_EQ(r.status, 400);
  CHECK(json(r)["error"] == "CO2: sólo con plazo, hasta 5 min");
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":0})").status, 400);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":6})").status, 400);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":5})").status, 200);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":false})").status, 200);
}

TEST_CASE("manual CO2: OFF sin plazo no vence aunque pasen mas de 30 min") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":false})").status, 200);
  constexpr uint32_t ms = 31U * 60000U;
  m.tick(cptest::at(10, 31), ms);
  auto s = state(m, ms, cptest::at(10, 31));
  CHECK(s["outputs"][0]["manual_cmd"]["on"] == false);
  CHECK(s["outputs"][0]["manual_remaining_s"].isNull());
}

TEST_CASE("extend CO2 ON: el resto no pasa de 5 min y minutes 0 se rechaza") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  CHECK_EQ(post(m, "manual", R"({"output":"p/co2","on":true,"minutes":1})").status, 200);
  auto r = post(m, "manual/extend", R"({"key":"p/co2","minutes":0})");
  CHECK_EQ(r.status, 400);
  CHECK(json(r)["error"] == "CO2: sólo con plazo, hasta 5 min");
  CHECK_EQ(post(m, "manual/extend", R"({"key":"p/co2","minutes":5})").status, 400);  // 1 + 5 = 6 min
  r = post(m, "manual/extend", R"({"key":"p/co2","minutes":4})");  // 1 + 4 = 5 min
  CHECK_EQ(r.status, 200);
  CHECK_EQ(json(r)["manual_remaining_s"].as<int>(), 300);
}

TEST_CASE("extend: manual-largo age is not restarted and deadline overflow is rejected") {
  Master m(nullptr, nullptr, nullptr); m.begin(); salidas(m);
  CHECK_EQ(post(m, "manual", R"({"output":"p/out","on":false,"minutes":780})").status, 200);
  constexpr uint32_t ms = 12U * 3600000U + 1000U;
  m.tick(cptest::at(22, 0, 1), ms);
  CHECK(m.room().alerts().active().count("manual-largo:p/out") == 1U);
  CHECK_EQ(post(m, "manual/extend", R"({"key":"p/out","minutes":15})", ms).status, 200);
  m.tick(cptest::at(22, 0, 1), ms);
  CHECK(m.room().alerts().active().count("manual-largo:p/out") == 1U);
  CHECK_EQ(state(m, ms)["outputs"][0]["since_s"].as<int>(), 43201);
  for (int i = 0; i < 7; ++i)
    CHECK_EQ(post(m, "manual/extend", R"({"key":"p/out","minutes":10080})", ms).status, 200);
  const auto before = state(m, ms)["outputs"][0]["manual_remaining_s"].as<int64_t>();
  const auto r = post(m, "manual/extend", R"({"key":"p/out","minutes":10080})", ms);
  CHECK_EQ(r.status, 400);
  CHECK(json(r)["error"] == "plazo manual fuera de rango");
  CHECK_EQ(state(m, ms)["outputs"][0]["manual_remaining_s"].as<int64_t>(), before);
}
