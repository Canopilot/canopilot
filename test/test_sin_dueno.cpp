// Una salida observada ON sin dueño se apaga desde el master, al arrancar o después.
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "config_json.h"
#include "devices.h"
#include "fakes.h"
#include "harness.h"
#include "room.h"

namespace {
using namespace cp;
using cptest::at;

bool last_on(const cptest::FakeIo &io, const std::string &key) {
  auto v = io.to(key);
  return !v.empty() && v.back().on;
}

bool any_on(const cptest::FakeIo &io, const std::string &key) {
  for (const auto &c : io.to(key))
    if (c.on) return true;
  return false;
}

TEST_CASE("sin dueño: ON observada al arrancar se apaga") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(RoomConfig{});
  room.on_device_state("alias/luz", true, at(12, 0), 1000);
  room.tick(at(12, 0), 1000);
  CHECK(!io.to("alias/luz").empty());
  CHECK(!last_on(io, "alias/luz"));
}

TEST_CASE("sin dueño: ON observada despues de varios ticks sin dueño se apaga") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(RoomConfig{});
  for (uint32_t t = 0; t <= 5000; t += 1000) room.tick(at(12, 0), t);
  CHECK(io.to("alias/luz").empty());
  room.on_device_state("alias/luz", true, at(12, 0), 6000);
  room.tick(at(12, 0), 6000);
  CHECK(!io.to("alias/luz").empty());
  CHECK(!last_on(io, "alias/luz"));
}

TEST_CASE("sin dueño: ON observada con dueño manual no se apaga") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(RoomConfig{});
  room.manual("alias/luz", true, 0);
  room.on_device_state("alias/luz", true, at(12, 0), 1000);
  for (uint32_t t = 1000; t <= 5000; t += 1000) {
    room.on_device_state("alias/luz", true, at(12, 0), t);
    room.tick(at(12, 0), t);
  }
  CHECK(any_on(io, "alias/luz"));
  for (const auto &c : io.to("alias/luz")) CHECK(c.on);
}

TEST_CASE("sin dueño: OFF observada no manda nada") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(RoomConfig{});
  room.on_device_state("alias/luz", false, at(12, 0), 1000);
  room.tick(at(12, 0), 1000);
  CHECK(io.to("alias/luz").empty());
}

TEST_CASE("sin dueño: tras el OFF, el equipo confirma apagado y no se repite") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(RoomConfig{});
  room.on_device_state("alias/luz", true, at(12, 0), 1000);
  room.tick(at(12, 0), 1000);
  room.on_device_state("alias/luz", false, at(12, 0), 2000);
  room.tick(at(12, 0), 2000);
  const size_t sent = io.to("alias/luz").size();
  for (uint32_t t = 3000; t <= 10000; t += 1000) {
    room.on_device_state("alias/luz", false, at(12, 0), t);
    room.tick(at(12, 0), t);
  }
  CHECK_EQ(io.to("alias/luz").size(), sent);
}

TEST_CASE("sin dueño: salida con apagar_sin_dueno false ON al arrancar sigue ON") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.sin_apagado_sin_dueno = {"alias/lamparas"};
  room.configure(cfg);
  room.on_device_state("alias/lamparas", true, at(12, 0), 1000);
  for (uint32_t t = 1000; t <= 10000; t += 1000) room.tick(at(12, 0), t);
  CHECK(io.to("alias/lamparas").empty());
}

TEST_CASE("sin dueño: deshumidificador ON sin dueno se apaga aunque Lamparas conserve la suya") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.sin_apagado_sin_dueno = {"alias/lamparas"};
  room.configure(cfg);
  room.on_device_state("alias/lamparas", true, at(12, 0), 1000);
  room.on_device_state("alias/deshumidificador", true, at(12, 0), 1000);
  room.tick(at(12, 0), 1000);
  CHECK(io.to("alias/lamparas").empty());
  CHECK(!io.to("alias/deshumidificador").empty());
  CHECK(!last_on(io, "alias/deshumidificador"));
}

TEST_CASE("sin dueño: apagar_sin_dueno se escribe y, si falta en la config, vale true") {
  std::vector<Device> devices(1);
  devices[0].id = "potencia";
  devices[0].host = "192.168.1.30";
  devices[0].status = DeviceStatus::CONFIRMED;
  devices[0].links = {{"switch/Lamparas", "potencia/lamparas", "", false}, {"switch/Salida 6", "potencia/deshumidificador", "deshumidificador"}};
  JsonDocument dv;
  write_devices(dv.to<JsonObject>(), devices, false);
  std::string text;
  serializeJson(dv, text);
  CHECK(text.find("\"apagar_sin_dueno\":false") != std::string::npos);
  std::vector<Device> back;
  std::string error;
  CHECK(read_devices(dv.as<JsonObjectConst>(), back, error));
  CHECK(!back[0].links[0].apagar_sin_dueno);
  CHECK(back[0].links[1].apagar_sin_dueno);
  JsonDocument old;
  CHECK(!deserializeJson(old, R"({"devices":[{"id":"potencia","host":"192.168.1.30","driver":"esphome","status":"confirmed","links":[{"entity":"switch/Salida 6","key":"potencia/deshumidificador","role":"deshumidificador"}]}]})"));
  std::vector<Device> old_back;
  CHECK(read_devices(old.as<JsonObjectConst>(), old_back, error));
  CHECK(old_back[0].links[0].apagar_sin_dueno);
}
}  // namespace
