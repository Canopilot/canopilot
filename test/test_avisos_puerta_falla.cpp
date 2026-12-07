// Avisos de puerta y de falla de un nodo (roles "puerta" y "falla" en binary_sensor).
// Puerta: avisa sólo si queda abierta N min seguidos, una vez por apertura; cerrarla cierra el aviso.
// Falla: encendida 60 s seguidos avisa con el nombre del sensor; se cierra al apagarse.
#include <string>

#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using cptest::at;
using cptest::FakeIo;

namespace {
constexpr uint32_t kMinute = 60000U;
constexpr uint32_t kSecond = 1000U;
constexpr uint32_t kDay = 24U * 60U * 60U * 1000U;
constexpr uint32_t kT0 = 1000000U;  // ms de arranque: lejos de cero para que el reloj de ms no sea el caso

RoomConfig with_roles() {
  RoomConfig cfg;
  cfg.roles["puerta"] = {"clima1/puerta"};
  cfg.roles["falla"] = {"riego1/flotantes"};
  return cfg;
}

// El nodo no vuelve a hablar durante la prueba: que no se calle a los 5 min y salga un «Sin señal» ajeno.
// El aviso de puerta viene apagado de fábrica: estas pruebas lo prenden a 10 min.
void keep_node_talking(Room &room, uint32_t repeat_ms = kDefaultAlertRepeatMs) {
  room.set_alert_timing(repeat_ms, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  room.set_door_open_ms(10U * kMinute);
}
}  // namespace

TEST_CASE("avisos-puerta: avisa una vez si queda abierta N min y cerrarla cierra el aviso") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(with_roles());
  keep_node_talking(room);
  room.on_sensor("clima1/puerta", 1.0f, kT0, at(10, 0));
  room.tick(at(10, 0), kT0 + 9 * kMinute + 59 * kSecond);
  CHECK(notify.texts.empty());
  room.tick(at(10, 10), kT0 + 10 * kMinute);
  CHECK_EQ(notify.texts.size(), 1U);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ Puerta abierta hace 10 min");
  room.tick(at(10, 20), kT0 + 20 * kMinute);
  room.tick(at(10, 30), kT0 + 25 * kMinute);
  CHECK_EQ(notify.texts.size(), 1U);  // sigue abierta: no repite
  room.on_sensor("clima1/puerta", 0.0f, kT0 + 26 * kMinute, at(10, 26));
  room.tick(at(10, 26), kT0 + 26 * kMinute);
  CHECK_EQ(notify.texts.size(), 2U);
  CHECK(notify.texts.size() == 2U && notify.texts[1] == "✅ Puerta cerrada");
  CHECK(room.alerts().active().empty());
}

TEST_CASE("avisos-puerta: una apertura nueva vuelve a avisar aunque no pasó el intervalo de repetición") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(with_roles());
  keep_node_talking(room, 30 * kMinute);  // repetir cada 30 min
  room.on_sensor("clima1/puerta", 1.0f, kT0, at(10, 0));
  room.tick(at(10, 10), kT0 + 10 * kMinute);
  room.on_sensor("clima1/puerta", 0.0f, kT0 + 10 * kMinute + 30 * kSecond, at(10, 10));
  room.tick(at(10, 10), kT0 + 10 * kMinute + 30 * kSecond);
  room.on_sensor("clima1/puerta", 1.0f, kT0 + 10 * kMinute + 36 * kSecond, at(10, 10));
  room.tick(at(10, 20), kT0 + 20 * kMinute + 36 * kSecond);
  CHECK_EQ(notify.texts.size(), 3U);
  CHECK(notify.texts.size() == 3U && notify.texts[2] == "⚠️ Puerta abierta hace 10 min");
}

TEST_CASE("avisos-falla: encendida 60 s seguidos avisa con su nombre y se cierra al apagarse") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(with_roles());
  keep_node_talking(room);
  room.watch_sensor("riego1/flotantes", {"riego1", "binary_sensor/Flotantes incoherentes",
                                          "Flotantes incoherentes"}, kT0);
  room.on_sensor("riego1/flotantes", 1.0f, kT0, at(10, 0));
  room.tick(at(10, 0), kT0 + 59 * kSecond);
  CHECK(notify.texts.empty());
  room.tick(at(10, 1), kT0 + 60 * kSecond);
  CHECK_EQ(notify.texts.size(), 1U);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ Flotantes incoherentes");
  room.on_sensor("riego1/flotantes", 0.0f, kT0 + 61 * kSecond, at(10, 1));
  room.tick(at(10, 1), kT0 + 61 * kSecond);
  CHECK_EQ(notify.texts.size(), 2U);
  CHECK(notify.texts.size() == 2U && notify.texts[1] == "✅ Flotantes incoherentes: normal de nuevo");
  CHECK(room.alerts().active().empty());
}

TEST_CASE("avisos-falla: un pulso de menos de 60 s no avisa") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(with_roles());
  keep_node_talking(room);
  room.watch_sensor("riego1/flotantes", {"riego1", "binary_sensor/Flotantes incoherentes",
                                          "Flotantes incoherentes"}, kT0);
  room.on_sensor("riego1/flotantes", 1.0f, kT0, at(10, 0));
  room.on_sensor("riego1/flotantes", 0.0f, kT0 + 30 * kSecond, at(10, 0));
  room.tick(at(10, 2), kT0 + 2 * kMinute);
  CHECK(notify.texts.empty());
  CHECK(room.alerts().active().empty());
}

TEST_CASE("avisos-puerta: un equipo en pausa de avisos no avisa la puerta") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(with_roles());
  keep_node_talking(room);
  room.alerts().set_pause("clima1", -1);
  room.on_sensor("clima1/puerta", 1.0f, kT0, at(10, 0));
  room.tick(at(10, 30), kT0 + 30 * kMinute);
  CHECK(notify.texts.empty());
  CHECK(room.alerts().active().empty());
}

TEST_CASE("avisos-puerta: de fábrica la puerta no avisa aunque quede abierta horas") {
  FakeIo io;
  cptest::FakeNotifier notify;
  Room room(&io, &notify, nullptr);
  room.configure(with_roles());
  room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDefaultSensorNoReadingMs, kDefaultSignalMaxAgeMs);
  room.on_sensor("clima1/puerta", 1.0f, kT0, at(10, 0));
  room.tick(at(14, 0), kT0 + 240 * kMinute);
  CHECK(notify.texts.empty());
  CHECK(room.alerts().active().empty());
}
