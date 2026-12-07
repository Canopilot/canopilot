#include <ArduinoJson.h>
#include "fakes.h"
#include "gateway.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {

// Riego con un binary_sensor de flujo, como en el Nodo de riego.
struct Riego {
  DeviceRegistry reg;
  DeviceGateway gateway{&reg};
  cptest::FakeIo io;
  cptest::FakeNotifier notify;
  Room room{&io, &notify, nullptr};
  Riego() {
    reg.add_manual(DriverKind::ESPHOME, "192.168.1.20", "riego1");
    reg.confirm("riego1", "", "cuarto", "riego", {{"binary_sensor/Flujo", "riego1/flujo", "flujo"}});
    room.watch_sensor("riego1/flujo", {"riego1", "binary_sensor/Flujo", "Flujo"}, 0);
  }
  void event(const char *body, uint32_t now) {
    SseEvent e;
    e.event = "state";
    e.data = body;
    this->gateway.on_esphome_event("riego1", e, this->room, at(10, 0), now);
  }
  // El nodo sigue vivo (otros sensores o el mismo nodo): sólo el binario está callado o desconocido.
  void tick(uint32_t now) {
    this->room.on_device_seen("riego1", now);
    this->room.tick(at(10, 12), now);
  }
  size_t sin_lectura() { return this->room.alerts().active().count("sin-lectura:riego1/flujo"); }
};

}  // namespace

TEST_CASE("binary-reading: missing reading stays unknown until a real OFF") {
  Riego r;
  float value = 0;
  r.event(R"({"id":"binary_sensor/Flujo"})", 1000);
  CHECK(!r.room.signals().get("riego1/flujo", 1000, value));
  r.event(R"({"id":"binary_sensor/Flujo","state":"ON"})", 2000);
  CHECK(r.room.signals().get("riego1/flujo", 2000, value));
  CHECK_EQ(value, 1.0f);
  r.event(R"({"id":"binary_sensor/Flujo","state":"unknown"})", 3000);
  CHECK(!r.room.signals().get("riego1/flujo", 3000, value));
  r.event(R"({"id":"binary_sensor/Flujo","state":"OFF"})", 4000);
  CHECK(r.room.signals().get("riego1/flujo", 4000, value));
  CHECK_EQ(value, 0.0f);
  r.event(R"({"id":"binary_sensor/Flujo","value":true})", 5000);
  CHECK(r.room.signals().get("riego1/flujo", 5000, value));
  CHECK_EQ(value, 1.0f);
  r.event(R"({"id":"binary_sensor/Flujo","value":false})", 6000);
  CHECK(r.room.signals().get("riego1/flujo", 6000, value));
  CHECK_EQ(value, 0.0f);
  r.event(R"({"id":"binary_sensor/Flujo","value":1e100})", 7000);
  CHECK(!r.room.signals().get("riego1/flujo", 7000, value));
}

TEST_CASE("binary-reading: silencio de un binario estable en ON no levanta sin lectura") {
  // La puerta del Potencia publica sólo al cambiar: 11 min en ON sin mensajes no es una falla.
  Riego r;
  r.event(R"({"id":"binary_sensor/Flujo","state":"ON"})", 2000);
  r.tick(700000);
  CHECK_EQ(r.sin_lectura(), 0u);
  r.tick(1400000);
  CHECK_EQ(r.sin_lectura(), 0u);
}

TEST_CASE("binary-reading: unknown explicito sostenido levanta sin lectura, y OFF lo resuelve") {
  Riego r;
  float value = 0;
  r.event(R"({"id":"binary_sensor/Flujo","state":"ON"})", 2000);
  r.event(R"({"id":"binary_sensor/Flujo","state":"unknown"})", 3000);
  // Menos de sensor_no_reading_ms desde el unknown: todavía no.
  r.tick(602000);
  CHECK_EQ(r.sin_lectura(), 0u);
  r.tick(603000);
  CHECK_EQ(r.sin_lectura(), 1u);
  r.event(R"({"id":"binary_sensor/Flujo","state":"OFF"})", 604000);
  CHECK(r.room.signals().get("riego1/flujo", 604000, value));
  CHECK_EQ(value, 0.0f);
  CHECK_EQ(r.sin_lectura(), 0u);
}
