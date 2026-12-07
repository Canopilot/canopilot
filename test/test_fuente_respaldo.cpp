// Fuente «principal con respaldo» (SourceOp::FIRST): manda el primer punto con dato vigente; el respaldo sólo entra
// si el principal se cae. Principal y respaldo miden el mismo aire: una diferencia sostenida avisa.
#include <cmath>
#include <string>

#include "config_json.h"
#include "controller.h"
#include "fakes.h"
#include "harness.h"
#include "room.h"
#include "signal_table.h"
#include "vpd.h"

using namespace cp;
using cptest::at;
using cptest::FakeIo;

namespace {
constexpr uint32_t kMinute = 60000U;
constexpr uint32_t kDay = 24U * 60U * 60U * 1000U;
constexpr uint32_t kT0 = 1000000U;
constexpr const char *kPairKey = "discrepan:c1/sht3x_44|c1/sht3x_45";

void feed(Room &room, uint32_t ms, float t44, float rh44, float t45, float rh45) {
  room.on_sensor("c1/sht3x_44/temp", t44, ms);
  room.on_sensor("c1/sht3x_44/rh", rh44, ms);
  room.on_sensor("c1/sht3x_45/temp", t45, ms);
  room.on_sensor("c1/sht3x_45/rh", rh45, ms);
}

// Un tick por minuto con lecturas frescas, de `from` a `to` minutos desde kT0.
void run(Room &room, int from, int to, float t44, float rh44, float t45, float rh45) {
  for (int m = from; m <= to; ++m) {
    const uint32_t ms = kT0 + static_cast<uint32_t>(m) * kMinute;
    feed(room, ms, t44, rh44, t45, rh45);
    room.tick(at(10, m % 60), ms);
  }
}

RoomConfig clima_with_backup(bool same_air = true) {
  RoomConfig cfg;
  cfg.virtuals.push_back({"c1", {SourceOp::FIRST, {"c1/sht3x_44", "c1/sht3x_45"}}, same_air, ""});
  return cfg;
}
}  // namespace

TEST_CASE("respaldo: manda el principal; sin él, el respaldo; sin ninguno, vencida") {
  SignalTable signals;
  signals.set("p/temp", 25.0f, 0);
  signals.set("r/temp", 26.0f, 0);
  const Source source{SourceOp::FIRST, {"p", "r"}};
  float v = 0.0f;
  CHECK(source_value(signals, source, Variable::TEMP, 0, v));
  CHECK_NEAR(v, 25.0, 1e-6);
  CHECK(source_members(signals, source, Variable::TEMP, 0) == std::vector<std::string>{"p"});
  signals.set("p/temp", NAN, 1000);  // el principal dejó de reportar
  CHECK(source_value(signals, source, Variable::TEMP, 1000, v));
  CHECK_NEAR(v, 26.0, 1e-6);
  CHECK(source_members(signals, source, Variable::TEMP, 1000) == std::vector<std::string>{"r"});
  signals.set("r/temp", NAN, 2000);
  CHECK(!source_value(signals, source, Variable::TEMP, 2000, v));
}

TEST_CASE("respaldo: el VPD de un virtual sale de la T y la HR de un mismo sensor, nunca mezcladas") {
  SignalTable signals;
  signals.set_virtuals({{"c1", SourceOp::FIRST, {"p", "r"}}});
  signals.set("p/temp", 25.0f, 0);
  signals.set("p/rh", 60.0f, 0);
  signals.set("r/temp", 27.0f, 0);
  signals.set("r/rh", 50.0f, 0);
  float v = 0.0f;
  CHECK(signals.point_value("c1", Variable::VPD, 0, v));
  CHECK_NEAR(v, vpd_air_kpa(25.0f, 60.0f), 1e-5);
  signals.set("p/rh", NAN, 1000);  // al principal se le cae la HR: no se arma un VPD con su T y la HR del respaldo
  CHECK(signals.point_value("c1", Variable::VPD, 1000, v));
  CHECK_NEAR(v, vpd_air_kpa(27.0f, 50.0f), 1e-5);
}

TEST_CASE("respaldo: «first» va y vuelve por JSON y es válido en un virtual") {
  JsonDocument doc;
  CHECK(deserializeJson(doc, R"({"virtuals":[{"id":"c1","op":"first","points":["c1/sht3x_44","c1/sht3x_45"],"same_air":true},
    {"id":"c2","op":"average","points":["a","b"],"same_air":true}]})") == DeserializationError::Ok);
  std::vector<VirtualSensor> list;
  std::string error;
  CHECK(read_virtuals(doc.as<JsonObjectConst>(), list, error));
  CHECK(list.size() == 2U && list[0].source.op == SourceOp::FIRST && list[0].same_air);
  CHECK(list.size() == 2U && !list[1].same_air);  // fuera de FIRST no significa nada: se descarta
  JsonDocument out;
  write_virtuals(out.to<JsonObject>(), list);
  CHECK(out["virtuals"][0]["same_air"] == true);
  CHECK(out["virtuals"][1]["same_air"].isNull());
  CHECK_EQ(std::string(to_string(SourceOp::FIRST)), std::string("first"));
}

TEST_CASE("respaldo: el par dentro de tolerancia no avisa; fuera 15 min seguidos avisa; al volver se cierra") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(clima_with_backup());
  room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  run(room, 0, 30, 25.0f, 60.0f, 25.4f, 63.5f);  // 0,4 °C y 3,5 % HR: dos sanos
  CHECK_EQ(room.alerts().active().count(kPairKey), 0U);
  run(room, 31, 44, 25.0f, 60.0f, 25.4f, 66.0f);  // 6 % HR: 14 min todavía no
  CHECK_EQ(room.alerts().active().count(kPairKey), 0U);
  CHECK(notify.texts.empty());
  run(room, 45, 46, 25.0f, 60.0f, 25.4f, 66.0f);
  CHECK_EQ(room.alerts().active().count(kPairKey), 1U);
  CHECK(notify.texts.size() == 1U &&
        notify.texts[0] == "⚠️ c1/sht3x_44 y c1/sht3x_45 no coinciden: 0,4 °C y 6,0 % HR de diferencia");
  run(room, 47, 48, 25.0f, 60.0f, 25.4f, 62.0f);
  CHECK_EQ(room.alerts().active().count(kPairKey), 0U);
}

TEST_CASE("respaldo: una diferencia que se corta reinicia la cuenta; sin dato de uno no se compara") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(clima_with_backup());
  room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  room.set_pair_check(0.6f, 5.0f, 15U * kMinute);
  run(room, 0, 10, 25.0f, 60.0f, 26.0f, 60.0f);   // 1 °C, 10 min
  run(room, 11, 11, 25.0f, 60.0f, 25.2f, 60.0f);  // vuelve un minuto
  run(room, 12, 25, 25.0f, 60.0f, 26.0f, 60.0f);  // 14 min más: no suma con los de antes
  CHECK_EQ(room.alerts().active().count(kPairKey), 0U);
  run(room, 26, 60, 25.0f, 60.0f, NAN, NAN);      // el respaldo sin dato: no hay par que comparar
  CHECK_EQ(room.alerts().active().count(kPairKey), 0U);
  CHECK(notify.texts.empty() || notify.texts.back().find("no coinciden") == std::string::npos);
}

TEST_CASE("respaldo: dos pares con el mismo umbral avisan cada uno por su lado") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  RoomConfig cfg;
  cfg.virtuals.push_back({"c1", {SourceOp::FIRST, {"c1/sht3x_44", "c1/sht3x_45"}}, true, ""});
  cfg.virtuals.push_back({"c2", {SourceOp::FIRST, {"c2/sht3x_46", "c2/sht3x_47"}}, true, ""});
  room.configure(cfg);
  room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  room.set_pair_check(0.6f, 5.0f, 15U * kMinute);
  constexpr const char *kPairC2 = "discrepan:c2/sht3x_46|c2/sht3x_47";
  // c1 se separa 6 % HR desde el minuto 31 (fuera de tolerancia); c2 queda con 3,5 % HR (dentro) todo el rato.
  for (int m = 0; m <= 46; ++m) {
    const uint32_t ms = kT0 + static_cast<uint32_t>(m) * kMinute;
    const float rh45 = m >= 31 ? 66.0f : 63.5f;
    room.on_sensor("c1/sht3x_44/temp", 25.0f, ms);
    room.on_sensor("c1/sht3x_44/rh", 60.0f, ms);
    room.on_sensor("c1/sht3x_45/temp", 25.4f, ms);
    room.on_sensor("c1/sht3x_45/rh", rh45, ms);
    room.on_sensor("c2/sht3x_46/temp", 25.0f, ms);
    room.on_sensor("c2/sht3x_46/rh", 60.0f, ms);
    room.on_sensor("c2/sht3x_47/temp", 25.4f, ms);
    room.on_sensor("c2/sht3x_47/rh", 63.5f, ms);
    room.tick(at(10, m % 60), ms);
  }
  CHECK_EQ(room.alerts().active().count(kPairKey), 1U);
  CHECK_EQ(room.alerts().active().count(kPairC2), 0U);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ c1/sht3x_44 y c1/sht3x_45 no coinciden: 0,4 °C y 6,0 % HR de diferencia");
}

TEST_CASE("respaldo: sin «mismo aire» (respaldo bajo canopy) no compara; con nombres visibles el aviso los usa") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(clima_with_backup(false));
  room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  run(room, 0, 30, 25.0f, 60.0f, 23.0f, 75.0f);  // bajo canopy: más fresco y húmedo de verdad
  CHECK_EQ(room.alerts().active().count(kPairKey), 0U);
  CHECK(notify.texts.empty());

  Room tubo(&io, &notify, nullptr);
  tubo.configure(clima_with_backup(true));
  tubo.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  tubo.set_point_names({{"c1/sht3x_44", "SHT31 tubo"}, {"c1/sht3x_45", "SHT30 tubo"}});
  run(tubo, 0, 16, 25.0f, 60.0f, 26.0f, 60.0f);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ SHT31 tubo y SHT30 tubo no coinciden: 1,0 °C y 0,0 % HR de diferencia");
}
