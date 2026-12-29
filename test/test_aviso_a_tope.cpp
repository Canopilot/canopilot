// Aviso «a tope». Resumen al día siguiente, no por hora: si ayer un equipo regulado
// (deshumidificador, humidificador, extractor, calefactor) estuvo prendido al menos el umbral (de fábrica 90 %,
// Ajustes › Avisos) del día local, un aviso por equipo, con el tiempo prendido real que calcula el master.
#include <string>
#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "output_duty.h"
#include "room.h"

using namespace cp;
using cptest::at;
using cptest::FakeIo;

namespace {
constexpr uint32_t kTopeMinute = 60000U;
constexpr uint32_t kTopeDay = 24U * 60U * kTopeMinute;
constexpr uint32_t kTopeT0 = 1000000U;

DutyTimeContext tope_context(const WallTime &w) {
  DutyTimeContext c;
  c.valid = w.valid;
  c.epoch_s = w.epoch_s;
  c.utc_offset_s = static_cast<int32_t>(static_cast<int64_t>(w.day) * kSecondsPerDay + w.sec_of_day - w.epoch_s);
  return c;
}

struct TopeRoom {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room{&io, &notify, nullptr};
  explicit TopeRoom(uint32_t pct = 90, std::map<std::string, std::vector<std::string>> roles = {
                                           {"deshumidificador", {"dh/rele"}}, {"extractor", {"ex/rele"}}, {"luz", {"luz/rele"}}}) {
    RoomConfig config;
    config.roles = std::move(roles);
    room.configure(config);
    room.set_alert_timing(kDefaultAlertRepeatMs, 3 * kTopeDay, 3 * kTopeDay, kDefaultSignalMaxAgeMs);
    room.set_duty_high_pct(pct);
  }
  // Un tick cada 10 min del día `day`: cada salida informa prendida si su minuto del día cae antes de su tope.
  void day(int d, int dh_on_min, int ex_on_min, int light_on_min = 1440) {
    for (int m = 0; m < 1440; m += 10) {
      const uint32_t now = kTopeT0 + static_cast<uint32_t>(d * 1440 + m) * kTopeMinute;
      const WallTime w = at(m / 60, m % 60, 0, d);
      room.on_device_state("dh/rele", m < dh_on_min, w, now);
      room.on_device_state("ex/rele", m < ex_on_min, w, now);
      room.on_device_state("luz/rele", m < light_on_min, w, now);
      room.tick(w, now);
    }
  }
  void midnight(int d) {
    const uint32_t now = kTopeT0 + static_cast<uint32_t>(d * 1440) * kTopeMinute;
    const WallTime w = at(0, 0, 0, d);
    room.on_device_state("dh/rele", false, w, now);
    room.on_device_state("ex/rele", false, w, now);
    room.tick(w, now);
  }
  bool active(const std::string &key) const { return room.alerts().active().count(key) != 0; }
  std::string text(const std::string &key) const {
    const auto it = room.alerts().active().find(key);
    return it == room.alerts().active().end() ? "" : it->second.text;
  }
};
}  // namespace

TEST_CASE("a tope: OutputDuty reparte el tiempo prendido por día local y guarda el de ayer") {
  OutputDuty duty;
  // Prendido de 20:00 del día 0 a 02:00 del día 1: 4 h para el día 0 y 2 h para el día 1.
  duty.observe(true, kTopeT0, tope_context(at(20, 0, 0, 0)));
  duty.advance(kTopeT0 + 6U * 60U * kTopeMinute, true, tope_context(at(2, 0, 0, 1)));
  uint32_t on_ms = 0;
  CHECK(duty.on_ms_of_day(0, on_ms));
  CHECK_EQ(on_ms, 4U * 60U * kTopeMinute);
  CHECK(duty.on_ms_of_day(1, on_ms));
  CHECK_EQ(on_ms, 2U * 60U * kTopeMinute);
  CHECK(!duty.on_ms_of_day(2, on_ms));
}

TEST_CASE("a tope: el deshumidificador prendido 94 % de ayer avisa una vez al empezar el día, con el tanque") {
  TopeRoom t;
  t.day(0, 1354, 0);  // 1354 de 1440 min = 94 %
  CHECK(!t.active("a-tope:dh/rele"));
  t.midnight(1);
  CHECK_EQ(t.text("a-tope:dh/rele"),
           "Ayer el deshumidificador estuvo prendido 94 % del tiempo: revisar el equipo (puede no dar abasto, tener el tanque lleno, una falla o estar apagado)");
  CHECK(!t.active("a-tope:ex/rele"));
  CHECK(!t.active("a-tope:luz/rele"));  // la luz no es un equipo regulado
  const auto ayer = [&] {
    size_t n = 0;
    for (const auto &x : t.notify.texts) n += x.find("Ayer ") != std::string::npos;
    return n;
  };
  CHECK_EQ(ayer(), 1U);
  t.day(1, 0, 0);
  CHECK_EQ(ayer(), 1U);  // no se repite durante el día: es un resumen
  t.midnight(2);
  CHECK(!t.active("a-tope:dh/rele"));  // el de anteayer se cierra
}

TEST_CASE("a tope: debajo del umbral no avisa; el umbral se cambia y 0 lo apaga") {
  TopeRoom t;
  t.day(0, 1200, 1300);  // 83 % y 90 %
  t.midnight(1);
  CHECK(!t.active("a-tope:dh/rele"));
  CHECK_EQ(t.text("a-tope:ex/rele"),
           "Ayer el extractor estuvo prendido 90 % del tiempo: revisar el equipo (puede no dar abasto, tener una falla o estar apagado)");
  TopeRoom bajo(80);
  bajo.day(0, 1200, 0);
  bajo.midnight(1);
  CHECK(bajo.active("a-tope:dh/rele"));
  TopeRoom apagado(0);
  apagado.day(0, 1440, 1440);
  apagado.midnight(1);
  CHECK(!apagado.active("a-tope:dh/rele"));
  CHECK(!apagado.active("a-tope:ex/rele"));
}

// Respuestas del orquestador (2026-12-06): el humidificador lleva «el tanque vacío»; con rótulo va el rótulo y sin él el
// rol («el extractor»), con lo que el master agrega para distinguir dos iguales.
TEST_CASE("a tope: el humidificador dice tanque vacío; con rótulo va el rótulo, sin él el rol") {
  TopeRoom t;
  RoomConfig config;
  config.roles = {{"humidificador", {"dh/rele"}}, {"extractor", {"ex/rele"}}};
  t.room.configure(config);
  t.room.set_duty_high_pct(90);
  t.room.alerts().set_names({}, {{"dh/rele", "Humi chico"}, {"ex/rele", "Extractor · Salida 2"}});
  t.day(0, 1354, 1354);
  t.midnight(1);
  CHECK_EQ(t.text("a-tope:dh/rele"),
           "Ayer Humi chico estuvo prendido 94 % del tiempo: revisar el equipo (puede no dar abasto, tener el tanque vacío, una falla o estar apagado)");
  CHECK_EQ(t.text("a-tope:ex/rele"),
           "Ayer el extractor · Salida 2 estuvo prendido 94 % del tiempo: revisar el equipo (puede no dar abasto, tener una falla o estar apagado)");
}

TEST_CASE("a tope: el aire prendido todo el día no avisa ni se vigila") {
  // La página Aire lo deja prendido y le mueve la consigna: su tiempo prendido no es el de su compresor.
  TopeRoom t(90, {{"aire", {"dh/rele"}}});
  t.day(0, 1440, 0);
  t.midnight(1);
  CHECK(!t.active("a-tope:dh/rele"));
  for (const auto &x : t.room.alert_watch(at(10, 0, 0, 1), kTopeT0)) CHECK(std::string(x.id) != "duty_high");
}

TEST_CASE("a tope: watch lo lista con un equipo regulado; off con 0 y sin hora no se evalúa") {
  TopeRoom t;
  const auto estado = [&](const WallTime &w, const char *&reason) {
    reason = nullptr;
    for (const auto &x : t.room.alert_watch(w, kTopeT0))
      if (std::string(x.id) == "duty_high") { reason = x.reason; return std::string(x.state); }
    return std::string();
  };
  const char *reason = nullptr;
  CHECK_EQ(estado(at(10, 0), reason), "on");
  CHECK_EQ(estado(WallTime{}, reason), "unavailable");
  CHECK_EQ(std::string(reason ? reason : ""), "no_clock");
  t.room.set_duty_high_pct(0);
  CHECK_EQ(estado(at(10, 0), reason), "off");
  FakeIo io;
  cptest::FakeNotifier notify;
  Room sin{&io, &notify, nullptr};
  for (const auto &x : sin.alert_watch(at(10, 0), kTopeT0)) CHECK(std::string(x.id) != "duty_high");
}

TEST_CASE("a tope: Ajustes guarda duty_high_pct (de fábrica 90, 0 o 50-100)") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  JsonDocument d;
  deserializeJson(d, m.api("GET", "/cp/api/settings", "", "", at(10, 0), 0).body);
  CHECK_EQ(d["duty_high_pct"].as<int>(), 90);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"duty_high_pct":40})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"duty_high_pct":101})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"duty_high_pct":0})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"duty_high_pct":75})", at(10, 0), 0).status, 200);
  deserializeJson(d, m.api("GET", "/cp/api/settings", "", "", at(10, 0), 0).body);
  CHECK_EQ(d["duty_high_pct"].as<int>(), 75);
}
