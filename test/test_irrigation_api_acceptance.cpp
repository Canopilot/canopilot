#include <string>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

JsonDocument parse_irrigation_state(const ApiResponse &response) {
  JsonDocument doc;
  deserializeJson(doc, response.body);
  return doc;
}

void start_acceptance_irrigation(Master &master) {
  master.begin();
  master.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  const ApiResponse confirm = master.api(
      "POST", "/cp/api/devices/confirm", "",
      R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
        {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
        {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
        {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})",
      at(10, 0), 0);
  CHECK_EQ(confirm.status, 200);
  CHECK_EQ(master.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":300})", at(10, 0), 0).status,
           200);
  master.tick(at(10, 0), 0);
  master.room().on_device_state("riego1/zona1", true, at(10, 0), 1000);
  master.tick(at(10, 0), 1000);
}

}  // namespace

TEST_CASE("irrigation API acceptance: pausa y reanudación publican etapas por API existente") {
  Master master(nullptr, nullptr, nullptr);
  start_acceptance_irrigation(master);

  CHECK_EQ(master.api("POST", "/cp/api/irrigate/pause", "", "{}", at(10, 0), 1000).status, 202);
  auto state = parse_irrigation_state(master.api("GET", "/cp/api/state", "", "", at(10, 0), 1000));
  CHECK(state["irrigation"]["stage"] == "pause_requested");
  master.tick(at(10, 0), 2000);
  master.room().on_device_state("riego1/bomba", false, at(10, 0), 2000);
  master.tick(at(10, 0), 3000);
  master.room().on_device_state("riego1/zona1", false, at(10, 0), 3000);
  master.tick(at(10, 0), 4000);
  state = parse_irrigation_state(master.api("GET", "/cp/api/state", "", "", at(10, 0), 4000));
  CHECK(state["irrigation"]["stage"] == "paused");

  CHECK_EQ(master.api("POST", "/cp/api/irrigate/resume", "", "{}", at(10, 0), 4000).status, 202);
  state = parse_irrigation_state(master.api("GET", "/cp/api/state", "", "", at(10, 0), 4000));
  CHECK(state["irrigation"]["stage"] == "resume_requested");
}
