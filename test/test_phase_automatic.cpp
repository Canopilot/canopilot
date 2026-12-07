#include <ArduinoJson.h>
#include <map>
#include "config_json.h"
#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
namespace {
struct AutoStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key]; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
WallTime date(int day, int hour = 10) {
  int32_t first = 0; CHECK(parse_phase_date("2026-10-01", first));
  return cptest::at(hour, 0, 0, first + day);
}
JsonDocument get(Master &m, const char *path = "phases", int day = 2) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, m.api("GET", std::string("/cp/api/") + path, "", "", date(day), 1000).body));
  return doc;
}
int post(Master &m, const std::string &body, const char *path = "phases") {
  return m.api("POST", std::string("/cp/api/") + path, "", body, date(0), 100).status;
}
std::string dump(const JsonDocument &doc) { std::string out; serializeJson(doc, out); return out; }
void plan(Master &m) {
  auto doc = get(m);
  doc["automatic"] = true; doc["gradient"] = true;
  auto p = doc["phases"][0];
  p["next"] = "flora"; p["started_on"] = "2026-10-01"; p["duration_days"] = 5;
  p["light_pct"] = nullptr;
  p["day"].clear(); p["day"]["temp"] = 28; p["day"]["rh"] = 60;
  p["night"].clear(); p["night"]["temp"] = 22; p["night"]["vpd"] = 1;
  auto next = doc["phases"][1];
  next["day"].clear(); next["day"]["temp"] = 20; next["day"]["rh"] = 40;
  next["night"].clear(); next["night"]["temp"] = 18; next["night"]["vpd"] = 0.6;
  CHECK_EQ(post(m, dump(doc)), 200);
}
}

TEST_CASE("automatic fases: default migracion y booleanos estrictos atomicos") {
  AutoStore store; Master m(&store, nullptr, nullptr); m.begin();
  auto doc = get(m); CHECK(!doc["automatic"].as<bool>()); CHECK(!doc["gradient"].as<bool>());
  CHECK_EQ(post(m, R"({"automatic":true,"gradient":true})"), 200);
  for (const char *bad : {"null", "1", "0", "\"true\"", "[]", "{}"}) {
    for (const char *key : {"automatic", "gradient"}) {
      CHECK_EQ(post(m, std::string("{\"") + key + "\":" + bad + "}"), 400);
      CHECK(m.room().phases().automatic()); CHECK(m.room().phases().gradient());
      auto full = get(m); JsonDocument value; CHECK(!deserializeJson(value, bad));
      full[key].set(value.as<JsonVariantConst>());
      PhaseTable table = m.room().phases(); std::string error;
      CHECK(!read_phases(full.as<JsonObjectConst>(), table, error)); CHECK(table.automatic());
    }
  }
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  CHECK(reboot.room().phases().automatic()); CHECK(reboot.room().phases().gradient());
  auto old = get(m); old.remove("automatic"); old.remove("gradient"); store.data["phases"] = dump(old);
  Master legacy(&store, nullptr, nullptr); legacy.begin();
  CHECK(!legacy.room().phases().automatic()); CHECK(!legacy.room().phases().gradient());
  CHECK_EQ(legacy.room().phases().phases().size(), 3U);
}

TEST_CASE("automatic fases: flags solos completos y patch conservan los omitidos") {
  Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
  CHECK_EQ(post(m, R"({"automatic":false})"), 200);
  CHECK(m.room().phases().gradient());
  auto doc = get(m); doc.remove("automatic"); doc.remove("gradient");
  CHECK_EQ(post(m, dump(doc)), 200); CHECK(!m.room().phases().automatic()); CHECK(m.room().phases().gradient());
  CHECK_EQ(post(m, R"({"patch":true,"automatic":true,"gradient":false,"phases":[{"name":"vege","duration_days":6}]})"), 200);
  CHECK(m.room().phases().automatic()); CHECK(!m.room().phases().gradient());
  CHECK_EQ(m.room().phases().active().duration_days, 6);
}

TEST_CASE("automatic fases: off pausa cadena y agenda sin borrar y on recupera") {
  for (const bool schedule : {false, true}) {
    Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
    CHECK_EQ(post(m, R"({"automatic":false})"), 200);
    if (schedule) CHECK_EQ(post(m, R"({"name":"secado","on":"2026-10-02"})", "phases/schedule"), 200);
    m.tick(date(10), 1000); CHECK_EQ(m.room().phases().active().name, "vege");
    CHECK(!m.room().alerts().active().count("fase-vencida"));
    if (schedule) CHECK_EQ(m.room().phases().scheduled_name(), "secado");
    CHECK_EQ(post(m, R"({"automatic":true})"), 200);
    m.tick(date(10), 2000); CHECK_EQ(m.room().phases().active().name, schedule ? "secado" : "flora");
    CHECK(m.room().phases().scheduled_name().empty());
  }
}

TEST_CASE("automatic fases: gradient requiere ambos flags y no altera luz ni CO2") {
  Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
  for (const bool automatic : {false, true}) for (const bool gradient : {false, true}) {
    m.room().phases().set_automatic(automatic); m.room().phases().set_gradient(gradient);
    auto doc = get(m); const bool ramp = automatic && gradient;
    CHECK_NEAR(doc["today"]["day"]["temp"].as<float>(), ramp ? 24 : 28, 0.0001);
    CHECK_NEAR(doc["today"]["day"]["rh"].as<float>(), ramp ? 50 : 60, 0.0001);
    CHECK_NEAR(doc["today"]["night"]["temp"].as<float>(), ramp ? 20 : 22, 0.0001);
    CHECK_NEAR(doc["today"]["night"]["vpd"].as<float>(), ramp ? 0.8 : 1, 0.0001);
    CHECK(doc["phases"][0]["day"]["final"].isNull());
    CHECK_EQ(m.room().phases().active().light_minutes, 18 * 60);
    CHECK_EQ(m.room().phases().active().light_pct, -1);
    ControllerConfig cfg; cfg.variable = Variable::CO2; cfg.targets = {{"vege", {900, 600}}, {"flora", {700, 400}}};
    Controller co2(cfg); float target = NAN;
    CHECK(co2.target_in(m.room().phases().climate_phase(m.room().phases().active()), true, target, 2));
    CHECK_NEAR(target, 900, 0.0001);
  }
}

TEST_CASE("automatic fases: finales manuales de cualquier campo ganan para toda fase") {
  Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
  CHECK_EQ(post(m, R"({"patch":true,"phases":[{"name":"vege","night":{"temp":22,"vpd":1,"final":{"temp":18}}}]})"), 200);
  auto doc = get(m);
  CHECK_NEAR(doc["today"]["day"]["temp"].as<float>(), 28, 0.0001);
  CHECK_NEAR(doc["today"]["night"]["temp"].as<float>(), 20, 0.0001);
  CHECK_EQ(post(m, R"({"automatic":false,"gradient":false})"), 200);
  CHECK_NEAR(get(m)["today"]["night"]["temp"].as<float>(), 20, 0.0001);
}

TEST_CASE("automatic fases: sin next fecha o duracion queda fija sin inventar rampa") {
  for (const char *patch : {R"({"next":null})", R"({"started_on":null})", R"({"duration_days":null})"}) {
    Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
    JsonDocument doc; CHECK(!deserializeJson(doc, patch)); doc["name"] = "vege";
    CHECK_EQ(post(m, std::string(R"({"patch":true,"phases":[)") + dump(doc) + "]}"), 200);
    CHECK_NEAR(get(m)["today"]["day"]["temp"].as<float>(), 28, 0.0001);
  }
  Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
  JsonDocument doc; CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/phases", "", "", WallTime{}, 0).body));
  CHECK_NEAR(doc["today"]["day"]["temp"].as<float>(), 28, 0.0001);
}

TEST_CASE("automatic fases: cambio HR VPD convierte el destino manteniendo modo actual") {
  PhaseTable phases; phases.set_automatic(true); phases.set_gradient(true);
  Phase a = phases.active(); a.started_on = "2026-10-01"; a.duration_days = 3; a.next = "flora";
  a.day = setpoint_by_rh(25, 60); a.night = setpoint_by_vpd(22, 1);
  Phase b = *phases.find("flora"); b.day = setpoint_by_vpd(24, 1.2); b.night = setpoint_by_rh(18, 70);
  CHECK(phases.upsert(a)); CHECK(phases.upsert(b));
  const auto effective = phases.climate_phase(a);
  const auto day = phase_setpoint(effective, true, 2), night = phase_setpoint(effective, false, 2);
  CHECK(day.by == HumidityBy::RH); CHECK(night.by == HumidityBy::VPD);
  CHECK_NEAR(day.rh_pct, setpoint_rh(b.day), 0.0001);
  CHECK_NEAR(night.vpd_kpa, setpoint_vpd(b.night), 0.0001);
}

TEST_CASE("automatic fases: Room aire today state y contexto comparten objetivo") {
  cptest::FakeLog log;
  Master m(nullptr, &log, nullptr); m.begin(); plan(m);
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.21", "fixture"));
  CHECK(m.registry().confirm("fixture", "fixture", "cuarto", "clima", {{"sensor/Temperatura", "fixture/temp", ""}}));
  CHECK_EQ(post(m, R"({"controllers":[{"id":"t","variable":"temp","source":{"op":"single","points":["fixture"]},"band":2,"outputs":[{"role":"extractor","direction":"lowers"}]}]})", "controllers"), 200);
  log.records.clear();  // Medir el contexto del tick, separado de las consultas de preparación.
  m.tick(date(2), 1000);
  auto state = get(m, "state");
  CHECK_NEAR(state["controllers"][0]["target"].as<float>(), 24, 0.0001);
  CHECK_NEAR(state["aire"]["target"].as<float>(), 24, 0.0001);
  CHECK_NEAR(get(m)["today"]["day"]["temp"].as<float>(), 24, 0.0001);
  bool found_context = false;
  for (const auto &record : log.records) {
    if (record.id != "analysis_context" || record.epoch_s != date(2).epoch_s) continue;
    found_context = true;
    CHECK(record.kind == LogKind::EVENT);
    CHECK_EQ(record.epoch_s, date(2).epoch_s);
    JsonDocument context; CHECK(!deserializeJson(context, record.value));
    CHECK_NEAR(context["phase"]["day"]["temp"].as<float>(), 24, 0.0001);
  }
  CHECK(found_context);
}
