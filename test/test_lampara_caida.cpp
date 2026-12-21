// Aviso «lámpara caída» (Ajustes, Avisos): con la orden a las luces sin cambios y en régimen, si la luz medida baja N %
// o más contra su propia mediana en TODOS los sensores de luz por más de 10 min, avisa. Sólo avisa: no toca el control.
#include <string>

#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using cptest::at;
using cptest::FakeIo;

namespace {
constexpr uint32_t kMinute = 60000U;
constexpr uint32_t kDay = 24U * 60U * 60U * 1000U;
constexpr uint32_t kT0 = 1000000U;

struct Setup {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room{&io, &notify, nullptr};
  explicit Setup(uint32_t pct = 15) {
    RoomConfig config;
    config.roles = {{"luz", {"luz1/rele"}}};
    room.configure(config);
    // Nadie más habla de más: que no salga un «Sin señal» ajeno.
    room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDay, kDefaultSignalMaxAgeMs);
    room.set_phase("flora", at(12, 0), kT0);
    room.set_lamp_drop_pct(pct);
  }
  // Un minuto de reloj por tick, la luz prendida y dos sensores de luz con lo que se les pasa (negativo = mudo).
  void minute(int n, float lux1, float lux2) {
    const uint32_t now = kT0 + static_cast<uint32_t>(n) * kMinute;
    const WallTime wall = at(12, n % 60);
    room.on_device_state("luz1/rele", true, wall, now);
    if (lux1 >= 0.0f) room.on_sensor("sen1/lux", lux1, now, wall);
    if (lux2 >= 0.0f) room.on_sensor("sen2/lux", lux2, now, wall);
    room.tick(wall, now);
  }
  void normal(int until) {
    for (int n = 0; n < until; ++n) minute(n, 400.0f, 300.0f);
  }
};
}  // namespace

TEST_CASE("lampara-caida: la luz cae en todos los sensores y avisa a los 10 min, no antes") {
  Setup t;
  t.normal(15);
  CHECK(t.notify.texts.empty());
  for (int n = 15; n < 25; ++n) t.minute(n, 200.0f, 150.0f);
  CHECK(t.notify.texts.empty());
  t.minute(25, 200.0f, 150.0f);
  CHECK_EQ(t.notify.texts.size(), 1U);
  CHECK(t.notify.texts.size() == 1U &&
        t.notify.texts[0] == "⚠️ Lámpara caída: la luz medida bajó 15 % o más en todos los sensores hace 10 min");
  CHECK_EQ(t.room.alerts().active().count("lampara-caida"), 1U);
}

TEST_CASE("lampara-caida: un solo sensor que baja no avisa") {
  Setup t;
  t.normal(15);
  for (int n = 15; n < 40; ++n) t.minute(n, 400.0f, 100.0f);
  CHECK(t.notify.texts.empty());
  CHECK_EQ(t.room.alerts().active().count("lampara-caida"), 0U);
}

TEST_CASE("lampara-caida: apagado (0) no avisa aunque la luz caiga") {
  Setup t(0);
  t.normal(15);
  for (int n = 15; n < 40; ++n) t.minute(n, 100.0f, 100.0f);
  CHECK(t.notify.texts.empty());
}

TEST_CASE("lampara-caida: un sensor mudo no se toma por caída") {
  Setup t;
  t.normal(15);
  for (int n = 15; n < 40; ++n) t.minute(n, 100.0f, -1.0f);
  CHECK(t.notify.texts.empty());
}

TEST_CASE("lampara-caida: al volver la luz manda «volvió» y la referencia no se corrió") {
  Setup t;
  t.normal(15);
  for (int n = 15; n <= 25; ++n) t.minute(n, 200.0f, 150.0f);
  CHECK_EQ(t.notify.texts.size(), 1U);
  t.minute(26, 400.0f, 300.0f);
  CHECK_EQ(t.notify.texts.size(), 2U);
  CHECK(t.notify.texts.size() == 2U && t.notify.texts[1] == "✅ La luz medida volvió");
  CHECK(t.room.alerts().active().empty());
}

TEST_CASE("lampara-caida: la vigilancia lo lista apagado, sin fuente o activo") {
  Setup t;
  const auto estado = [&](Room &r) {
    for (const auto &w : r.alert_watch(at(12, 0), kT0 + 3U * kMinute))
      if (std::string(w.id) == "lamp_drop") return std::string(w.state);
    return std::string("falta");
  };
  CHECK_EQ(estado(t.room), "no_source");
  t.normal(3);
  CHECK_EQ(estado(t.room), "on");
  t.room.set_lamp_drop_pct(0);
  CHECK_EQ(estado(t.room), "off");
}
