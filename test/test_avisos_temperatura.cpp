// Aviso de temperatura del cuarto (Ajustes, Avisos): alta y baja, en 0 de fábrica (no avisan).
// Mira todos los sensores de temperatura, avisa con el peor y se cierra con «Volvió» medio grado adentro del límite.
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
constexpr uint32_t kT0 = 1000000U;  // ms de arranque: lejos de cero para que el reloj de ms no sea el caso

// El nodo no vuelve a hablar durante la prueba: que no se calle a los 5 min y salga un «Sin señal» ajeno.
void quiet_timing(Room &room) {
  room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
}
}  // namespace

TEST_CASE("avisos-temperatura: de fábrica no avisa, por más calor que haga") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(RoomConfig{});
  quiet_timing(room);
  room.on_sensor("clima1/temp", 40.0f, kT0, at(10, 0));
  room.on_sensor("clima2/temp", 5.0f, kT0, at(10, 0));
  room.tick(at(10, 0), kT0);
  CHECK(notify.texts.empty());
  CHECK(room.alerts().active().empty());
}

TEST_CASE("avisos-temperatura: alta avisa con el peor sensor, no va y viene con el ruido y vuelve con margen") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(RoomConfig{});
  quiet_timing(room);
  room.set_point_names({{"clima2", "Clima de atrás"}});
  room.set_temp_alerts(30.0f, 0.0f);
  room.on_sensor("clima1/temp", 29.0f, kT0, at(10, 0));
  room.on_sensor("clima2/temp", 30.0f, kT0, at(10, 0));
  room.tick(at(10, 0), kT0);
  CHECK(notify.texts.empty());  // en el límite justo todavía no
  room.on_sensor("clima2/temp", 31.24f, kT0 + kMinute, at(10, 1));
  room.tick(at(10, 1), kT0 + kMinute);
  CHECK_EQ(notify.texts.size(), 1U);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ Temperatura alta: 31,2 °C en Clima de atrás (avisa desde 30 °C)");
  // Baja apenas del límite: sigue activo (margen de medio grado) y no repite antes del intervalo.
  room.on_sensor("clima2/temp", 29.8f, kT0 + 2 * kMinute, at(10, 2));
  room.tick(at(10, 2), kT0 + 2 * kMinute);
  CHECK_EQ(notify.texts.size(), 1U);
  CHECK_EQ(room.alerts().active().count("temp-alta"), 1U);
  // Con 29,8 bajo un límite de 30 el aviso dice por qué sigue.
  CHECK_EQ(room.alerts().active().at("temp-alta").text,
           std::string("Temperatura alta: 29,8 °C en Clima de atrás (avisa desde 30 °C, se cierra bajo 29,5 °C)"));
  room.on_sensor("clima2/temp", 29.4f, kT0 + 3 * kMinute, at(10, 3));
  room.on_sensor("clima1/temp", 29.0f, kT0 + 3 * kMinute, at(10, 3));
  room.tick(at(10, 3), kT0 + 3 * kMinute);
  CHECK_EQ(notify.texts.size(), 2U);
  CHECK(notify.texts.size() == 2U && notify.texts[1] == "✅ Temperatura normal de nuevo");
  CHECK(room.alerts().active().empty());
}

TEST_CASE("avisos-temperatura: baja avisa con el más frío; sacar el límite cierra el aviso sin mensaje") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(RoomConfig{});
  quiet_timing(room);
  room.set_temp_alerts(0.0f, 18.0f);
  room.on_sensor("clima1/temp", 17.5f, kT0, at(3, 0));
  room.on_sensor("clima2/temp", 19.0f, kT0, at(3, 0));
  room.tick(at(3, 0), kT0);
  CHECK_EQ(notify.texts.size(), 1U);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ Temperatura baja: 17,5 °C en clima1 (avisa por debajo de 18 °C)");
  room.set_temp_alerts(0.0f, 0.0f);
  room.tick(at(3, 1), kT0 + kMinute);
  CHECK_EQ(notify.texts.size(), 1U);
  CHECK(room.alerts().active().empty());
}
