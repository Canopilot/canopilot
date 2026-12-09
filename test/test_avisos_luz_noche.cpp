// Aviso «luz en la noche» (Ajustes, Avisos): con las luces por horario y una fase con noche, una luz informada
// prendida o lux de día durante la noche programada, sostenido N min, avisa. Sólo avisa: no toca el control.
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
  explicit Setup(const char *phase = "flora") {
    RoomConfig config;
    config.roles = {{"luz", {"luz1/rele"}}};
    room.configure(config);
    // Nadie más habla durante la prueba: que no salga un «Sin señal» ajeno.
    room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDay, kDefaultSignalMaxAgeMs);
    room.set_phase(phase, at(2, 0), kT0);
  }
  // Un minuto de reloj por tick, con la luz informada prendida (o no) y un lux opcional.
  void minute(int n, bool light_on, float lux = -1.0f, int hour = 2) {
    const uint32_t now = kT0 + static_cast<uint32_t>(n) * kMinute;
    room.on_device_state("luz1/rele", light_on, at(hour, n % 60), now);
    if (lux >= 0.0f) room.on_sensor("luz1/lux", lux, now, at(hour, n % 60));
    room.tick(at(hour, n % 60), now);
  }
};
}  // namespace

TEST_CASE("luz-noche: manual ON a las 2 de la mañana en flora avisa a los 10 min, no antes, y dice qué se vio") {
  Setup t;
  t.room.set_point_names({});
  for (int n = 0; n < 10; ++n) t.minute(n, true);
  CHECK(t.notify.texts.empty());
  CHECK_EQ(t.room.alerts().active().count("luz-noche"), 0U);
  t.minute(10, true);
  CHECK_EQ(t.notify.texts.size(), 1U);
  CHECK(t.notify.texts.size() == 1U && t.notify.texts[0] == "⚠️ Salida de luz prendida en la noche hace 10 min: luz1/rele");
}

TEST_CASE("luz-noche: vuelve a oscuro y manda «Volvió»") {
  Setup t;
  for (int n = 0; n <= 10; ++n) t.minute(n, true);
  CHECK_EQ(t.notify.texts.size(), 1U);
  t.minute(11, false);
  CHECK_EQ(t.notify.texts.size(), 2U);
  CHECK(t.notify.texts.size() == 2U && t.notify.texts[1] == "✅ Ya no hay luz en la noche");
  CHECK(t.room.alerts().active().empty());
}

TEST_CASE("luz-noche: tres minutos sin dato fresco pausan la cuenta sin reiniciarla") {
  Setup t;
  for (int n = 0; n <= 4; ++n) t.minute(n, true);
  // El último ON sigue fresco hasta el minuto 7; 8, 9 y 10 son desconocidos.
  for (int n = 5; n <= 10; ++n)
    t.room.tick(at(2, n), kT0 + static_cast<uint32_t>(n) * kMinute);
  for (int n = 11; n <= 12; ++n) t.minute(n, true);
  CHECK(t.notify.texts.empty());
  t.minute(13, true);  // 10 min conocidos + 3 min sin dato
  CHECK_EQ(t.notify.texts.size(), 1U);
  CHECK_EQ(t.room.alerts().active().count("luz-noche"), 1U);
}

TEST_CASE("luz-noche: perder el dato fresco con aviso activo no manda «Volvió»") {
  Setup t;
  for (int n = 0; n <= 10; ++n) t.minute(n, true);
  CHECK_EQ(t.notify.texts.size(), 1U);
  for (int n = 11; n <= 16; ++n)
    t.room.tick(at(2, n), kT0 + static_cast<uint32_t>(n) * kMinute);
  CHECK_EQ(t.notify.texts.size(), 1U);
  CHECK_EQ(t.room.alerts().active().count("luz-noche"), 1U);
  t.minute(17, true);
  CHECK_EQ(t.notify.texts.size(), 1U);
  CHECK_EQ(t.room.alerts().active().count("luz-noche"), 1U);
  t.minute(18, false);
  CHECK_EQ(t.notify.texts.size(), 2U);
  CHECK(t.notify.texts.size() == 2U && t.notify.texts.back().rfind("✅", 0) == 0);
}

TEST_CASE("luz-noche: una fuente fresca que ve luz sigue contando aunque la otra venza") {
  Setup lux;
  lux.minute(0, true, 300.0f);
  for (int n = 1; n <= 10; ++n) {
    const uint32_t now = kT0 + static_cast<uint32_t>(n) * kMinute;
    lux.room.on_sensor("luz1/lux", 300.0f, now, at(2, n));
    lux.room.tick(at(2, n), now);  // la salida vence, el sensor sigue viendo luz
  }
  CHECK_EQ(lux.notify.texts.size(), 1U);
  Setup output;
  output.minute(0, true, 300.0f);
  for (int n = 1; n <= 10; ++n) output.minute(n, true);  // vence el sensor, la salida sigue ON
  CHECK_EQ(output.notify.texts.size(), 1U);
}

TEST_CASE("luz-noche: un corte reinicia la cuenta (sostenido sin cortes)") {
  Setup t;
  for (int n = 0; n < 8; ++n) t.minute(n, true);
  t.minute(8, false);
  for (int n = 9; n <= 18; ++n) t.minute(n, true);  // 9 min seguidos desde el corte
  CHECK(t.notify.texts.empty());
  t.minute(19, true);
  CHECK_EQ(t.notify.texts.size(), 1U);
}

TEST_CASE("luz-noche: lux 300 de noche avisa con el sensor; lux 300 de día no") {
  Setup night;
  night.room.set_point_names({{"luz1", "Luz de la sala"}});
  for (int n = 0; n <= 10; ++n) night.minute(n, false, 300.0f);
  CHECK_EQ(night.notify.texts.size(), 1U);
  CHECK(night.notify.texts.size() == 1U &&
        night.notify.texts[0] == "⚠️ Luz detectada en la noche hace 10 min: Luz de la sala marca 300 lx");
  Setup day;
  for (int n = 0; n <= 30; ++n) day.minute(n, false, 300.0f, 10);  // 10:00, flora prendida de 6 a 18
  CHECK(day.notify.texts.empty());
  CHECK(day.room.alerts().active().empty());
}

TEST_CASE("luz-noche: lux bajo el «apaga» no avisa") {
  Setup t;
  for (int n = 0; n <= 30; ++n) t.minute(n, false, 100.0f);
  CHECK(t.notify.texts.empty());
}

TEST_CASE("luz-noche: fase 24/0, fase apagada y N = 0 no avisan nunca") {
  {
    Setup t;
    PhaseTable full;
    Phase all = *full.find("flora");
    all.light_minutes = 1440;
    CHECK(full.upsert(all));
    CHECK(full.activate("flora"));
    t.room.set_phases(full, at(2, 0), kT0);
    for (int n = 0; n <= 30; ++n) t.minute(n, true, 500.0f);
    CHECK(t.notify.texts.empty());
  }
  {
    Setup t("secado");  // luces apagadas todo el día: sin noche que cuidar
    for (int n = 0; n <= 30; ++n) t.minute(n, true, 500.0f);
    CHECK(t.notify.texts.empty());
  }
  {
    Setup t;
    t.room.set_light_night_ms(0);
    for (int n = 0; n <= 30; ++n) t.minute(n, true, 500.0f);
    CHECK(t.notify.texts.empty());
  }
}

TEST_CASE("luz-noche: amanece con la luz prendida = «Volvió»") {
  Setup t;
  for (int n = 0; n <= 10; ++n) t.minute(n, true);
  CHECK_EQ(t.notify.texts.size(), 1U);
  t.minute(0, true, -1.0f, 6);  // 06:00: empieza el día programado
  CHECK_EQ(t.notify.texts.size(), 2U);
}
