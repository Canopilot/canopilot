#include "devices.h"
#include "fakes.h"
#include "gateway.h"
#include "harness.h"
#include "room.h"

// Regresión: el link "POWER" sin número recibe el estado del relé 1, igual que ya
// recibía la orden (gateway.cpp:171). Antes el estado se buscaba sólo como "POWER<n>" y el link "POWER"
// nunca lo recibía.

using namespace cp;

TEST_CASE("tasmota: control, link POWER1 recibe el estado de un relé único") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  DeviceRegistry reg;
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.40", "tasmota1");
  reg.confirm("tasmota1", "", "cuarto", "x", {{"POWER1", "tasmota1/r1", ""}});
  DeviceGateway gw(&reg);
  gw.on_tasmota_status("tasmota1", R"({"StatusSTS":{"POWER":"ON"}})", room, cptest::at(12, 0), 1000);
  bool on = false;
  CHECK(room.observed("tasmota1/r1", on));
  CHECK(on);
}

TEST_CASE("tasmota: link POWER sin número debe recibir el mismo estado que POWER1") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  DeviceRegistry reg;
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.40", "tasmota1");
  reg.confirm("tasmota1", "", "cuarto", "x", {{"POWER", "tasmota1/r1", ""}});
  DeviceGateway gw(&reg);
  // El comando ya lo acepta como relé 1: el estado tiene que llegar igual.
  gw.on_tasmota_status("tasmota1", R"({"StatusSTS":{"POWER":"ON"}})", room, cptest::at(12, 0), 1000);
  bool on = false;
  CHECK(room.observed("tasmota1/r1", on));
  CHECK(on);
}
