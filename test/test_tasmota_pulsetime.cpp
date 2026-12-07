#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
void setup_pulse(Master &m) {
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
      R"({"driver":"tasmota","host":"192.0.2.1","id":"fixture"})", at(10,0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
      R"({"id":"fixture","kind":"enchufe","links":[{"entity":"POWER2","key":"fixture/r2","role":"zona1"}]})", at(10,0), 0).status, 200);
  m.take_outbox();
}
std::vector<HttpRequest> commands(Master &m) {
  std::vector<HttpRequest> out;
  for (const auto &r : m.take_outbox()) if (r.output == "fixture/r2") out.push_back(r);
  return out;
}
}

TEST_CASE("tasmota pulsetime: master confirma el tope antes de mandar ON") {
  Master m(nullptr, nullptr, nullptr); setup_pulse(m);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "",
      R"({"output":"fixture/r2","on":true,"minutes":1})", at(10,0), 1000).status, 200);
  m.tick(at(10,0), 1000);
  auto out = commands(m); CHECK_EQ(out.size(), size_t{1});
  if (out.size() != 1) return;
  CHECK_EQ(out[0].path, std::string("/cm?cmnd=PulseTime2"));
  CHECK(wants_response(out[0]));
  m.on_response(out[0], 200, R"({"PulseTime2":{"Set":0,"Remaining":0}})", at(10,0), 1001);
  out = commands(m); CHECK_EQ(out.size(), size_t{1});
  if (out.size() != 1) return;
  CHECK_EQ(out[0].path, std::string("/cm?cmnd=PulseTime2%20190"));
  CHECK(wants_response(out[0]));
  m.on_response(out[0], 200, R"({"PulseTime2":{"Set":190,"Remaining":190}})", at(10,0), 1002);
  out = commands(m); CHECK_EQ(out.size(), size_t{1});
  if (out.size() == 1) CHECK_EQ(out[0].path, std::string("/cm?cmnd=Power2%20On"));
}

TEST_CASE("tasmota pulsetime: conserva el valor exacto, desactiva uno anterior con cero y exige acuse") {
  DeviceRegistry registry;
  Device device;
  device.id = "fixture";
  device.driver = DriverKind::TASMOTA;
  device.status = DeviceStatus::CONFIRMED;
  device.links = {{"POWER2", "fixture/r2", ""}};
  registry.replace_all({device});
  DeviceGateway gateway(&registry);
  Command command;
  command.output = "fixture/r2";
  command.on = true;
  command.hw_max_s = 11;
  HttpRequest query, next, on;
  CHECK(gateway.build_command(command, query));
  CHECK(gateway.continue_tasmota_pulse(query, R"({"PulseTime2":{"Set":110,"Remaining":1}})", on));
  CHECK_EQ(on.path, std::string("/cm?cmnd=Power2%20On"));
  CHECK(!gateway.continue_tasmota_pulse(query, R"({"PulseTime1":{"Set":110}})", on));
  command.hw_max_s = 12;
  CHECK(gateway.build_command(command, query));
  CHECK(gateway.continue_tasmota_pulse(query, R"({"PulseTime2":{"Set":110}})", next));
  CHECK_EQ(next.path, std::string("/cm?cmnd=PulseTime2%20112"));
  CHECK(!gateway.continue_tasmota_pulse(next, R"({"PulseTime2":{"Set":110}})", on));
  command.hw_max_s = 0;
  CHECK(gateway.build_command(command, query));
  CHECK(gateway.continue_tasmota_pulse(query, R"({"PulseTime2":{"Set":110}})", next));
  CHECK_EQ(next.path, std::string("/cm?cmnd=PulseTime2%200"));
  CHECK(gateway.continue_tasmota_pulse(next, R"({"PulseTime2":{"Set":0}})", on));
  CHECK_EQ(on.path, std::string("/cm?cmnd=Power2%20On"));
  command.on = false;
  CHECK(gateway.build_command(command, next));
  CHECK_EQ(next.path, std::string("/cm?cmnd=Power2%20Off"));
}

TEST_CASE("tasmota pulsetime: un OFF invalida una consulta ON en vuelo") {
  Master m(nullptr, nullptr, nullptr); setup_pulse(m);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"fixture/r2","on":true,"minutes":1})", at(10,0), 1000).status, 200);
  m.tick(at(10,0), 1000);
  auto out = commands(m);
  CHECK_EQ(out.size(), 1U);
  if (out.size() != 1) return;
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"fixture/r2","on":false})", at(10,0), 1100).status, 200);
  m.tick(at(10,0), 1200);
  commands(m);
  m.on_response(out.front(), 200, R"({"PulseTime2":{"Set":190}})", at(10,0), 1300);
  CHECK(commands(m).empty());
}
