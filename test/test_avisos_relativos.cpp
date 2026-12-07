// Desvíos sostenidos respecto del objetivo, sin intervenir salidas.
#include <limits>
#include <ArduinoJson.h>
#include "config_json.h"
#include "fakes.h"
#include "harness.h"
#include "room.h"
using namespace cp;
namespace {
constexpr uint32_t M = 60000U;
RoomConfig relative_config() {
  RoomConfig c;
  for (auto variable : {Variable::TEMP, Variable::RH, Variable::CO2}) {
    ControllerConfig cc;
    cc.id = to_string(variable); cc.variable = variable;
    cc.source = Source{SourceOp::SINGLE, {"clima"}}; cc.band = band_floor(variable);
    const float target = variable == Variable::TEMP ? 25.0f : variable == Variable::RH ? 60.0f : 800.0f;
    cc.targets = {{"vege", {target, target}}}; c.controllers.push_back(cc);
  }
  return c;
}
void sample(Room &room, uint32_t ms, float temp = 18.6f, float rh = 30.0f, float co2 = 1419.0f) {
  for (auto v : {std::make_pair("temp", temp), {"rh", rh}, {"co2", co2}})
    room.on_sensor(std::string("clima/") + v.first, v.second, ms, cptest::at(10, 0));
  room.tick(cptest::at(10, 0), ms);
}
}
TEST_CASE("avisos-relativos: frío, aire seco y CO2 alto esperan 15 minutos y conservan absolutos") {
  cptest::FakeIo io; cptest::FakeNotifier notify; Room room(&io, &notify, nullptr);
  room.configure(relative_config()); room.set_temp_alerts(35, 15);
  sample(room, 0);
  for (uint32_t t = M; t < 15*M; t += M) sample(room, t);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 0U);
  sample(room, 15*M);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 1U);
  CHECK_EQ(room.alerts().active().count("relativo:rh:baja"), 1U);
  CHECK_EQ(room.alerts().active().count("relativo:co2:alta"), 1U);
  sample(room, 16*M, 14, 60, 800);
  CHECK_EQ(room.alerts().active().count("temp-baja"), 1U);
  CHECK_EQ(room.alerts().active().count("relativo:rh:baja"), 0U);
  CHECK_EQ(room.alerts().active().count("relativo:co2:alta"), 0U);
  CHECK(io.sent.empty());
}
TEST_CASE("avisos-relativos: recuperación, dato vencido y cambio de objetivo reinician la espera") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr); room.configure(relative_config());
  sample(room, 0); sample(room, M, 25, 60, 800); sample(room, 2*M);
  room.tick(cptest::at(10, 0), 10*M);
  sample(room, 11*M); sample(room, 15*M);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 0U);
  for (auto &ctrl : room.controllers()) if (ctrl.config().variable == Variable::TEMP)
    ctrl.set_target(room.phases().active().name, {26, 26});
  for (uint32_t t = 16*M; t <= 30*M; t += M) sample(room, t);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 0U);
  sample(room, 31*M);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 1U);
  sample(room, 32*M, 25.9f, 60, 800);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 0U);
}
TEST_CASE("avisos-relativos: lecturas ausentes o no finitas no disparan") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr); room.configure(relative_config());
  for (uint32_t t = 0; t <= 15*M; t += M) room.tick(cptest::at(10, 0), t);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 0U);
  const float invalid = std::numeric_limits<float>::quiet_NaN();
  for (uint32_t t = 16*M; t <= 31*M; t += M) sample(room, t, invalid, invalid, invalid);
  CHECK_EQ(room.alerts().active().count("relativo:temp:baja"), 0U);
  CHECK_EQ(room.alerts().active().count("relativo:rh:baja"), 0U);
  CHECK_EQ(room.alerts().active().count("relativo:co2:alta"), 0U);
}
TEST_CASE("avisos-relativos: ajustes tienen defaults, persisten y rechazan rangos inválidos") {
  MasterSettings s; JsonDocument d; std::string error;
  write_master_settings(d.to<JsonObject>(), s, false);
  CHECK_NEAR(d["relative_temp_c"].as<float>(), 5, 0.01);
  CHECK_NEAR(d["relative_rh_pct"].as<float>(), 15, 0.01);
  CHECK_EQ(d["relative_co2_ppm"].as<int>(), 500);
  CHECK_EQ(d["relative_sustain_min"].as<int>(), 15);
  deserializeJson(d, R"({"relative_temp_c":3,"relative_rh_pct":10,"relative_co2_ppm":400,"relative_sustain_min":7})");
  CHECK(read_master_settings(d.as<JsonObjectConst>(), s, error, true));
  JsonDocument out; write_master_settings(out.to<JsonObject>(), s, false);
  CHECK_EQ(out["relative_sustain_min"].as<int>(), 7);
  CHECK_NEAR(out["relative_temp_c"].as<float>(), 3, 0.01);
  for (const char *bad : {R"({"relative_sustain_min":0})", R"({"relative_temp_c":-1})", R"({"relative_rh_pct":101})", R"({"relative_co2_ppm":5001})"}) {
    deserializeJson(d, bad); CHECK(!read_master_settings(d.as<JsonObjectConst>(), s, error, true));
  }
}
