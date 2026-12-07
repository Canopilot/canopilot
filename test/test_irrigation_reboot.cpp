#include <ArduinoJson.h>
#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
namespace {
struct RebootStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
void prepare_reboot(Master &m, bool valve = false) {
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "127.0.0.1", "nodo", false, 100);
  const std::string extra = valve ? R"(,{"entity":"switch/Z1","key":"nodo/z1","role":"zona1"})" : "";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
    R"({"id":"nodo","room":"cuarto","kind":"riego","links":[{"entity":"switch/Bomba","key":"nodo/bomba","role":"bomba"})" + extra + "]}", {}, 100).status, 200);
  m.take_outbox();
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", {}, 200).status, 200);
  m.tick({}, 1000); m.take_outbox();
}
void report_reboot(Master &m, const std::string &name, bool on, uint32_t ms) {
  SseEvent e; e.event = "state";
  e.data = "{\"id\":\"switch/" + name + "\",\"state\":\"" + (on ? "ON" : "OFF") + "\",\"value\":" + (on ? "true" : "false") + "}";
  m.on_esphome_event("nodo", e, {}, ms);
}
JsonDocument reboot_state(Master &m, uint32_t ms = 100) {
  JsonDocument d;
  CHECK(!deserializeJson(d, m.api("GET", "/cp/api/state", "", "", {}, ms).body));
  return d;
}
void assert_reboot(RebootStore &store, const std::string &stage) {
  Master boot(&store, nullptr, nullptr); boot.begin();
  auto d = reboot_state(boot);
  CHECK_EQ(d["irrigation"]["interrupted_boot"]["zone"].as<int>(), 1);
  CHECK_EQ(d["irrigation"]["interrupted_boot"]["stage"].as<std::string>(), stage);
  CHECK(!d["irrigation"]["running"].as<bool>());
  CHECK_EQ(d["irrigation"]["queued"].as<int>(), 0);
  boot.tick({}, 200);
  for (const auto &r : boot.take_outbox()) CHECK(r.path.find("turn_on") == std::string::npos);
  Master again(&store, nullptr, nullptr); again.begin();
  CHECK_EQ(reboot_state(again)["irrigation"]["interrupted_boot"]["stage"].as<std::string>(), stage);
}
}
TEST_CASE("riego reinicio: pedido ON no es etapa confirmada; reporte sobrevive sin reloj y no reanuda") {
  RebootStore store; Master m(&store, nullptr, nullptr); prepare_reboot(m);
  assert_reboot(store, "unconfirmed");
  report_reboot(m, "Bomba", true, 1100);
  assert_reboot(store, "pumping");
}
TEST_CASE("riego reinicio: conserva valvula confirmada mientras espera bomba; cierre confirmado limpia activo") {
  RebootStore store; Master m(&store, nullptr, nullptr); prepare_reboot(m, true);
  report_reboot(m, "Z1", true, 1100);
  m.tick({}, 2000); m.take_outbox();
  assert_reboot(store, "valve_open");
  report_reboot(m, "Bomba", true, 2100);
  assert_reboot(store, "pumping");
  CHECK_EQ(m.api("POST", "/cp/api/irrigate/stop", "", "{}", {}, 2200).status, 200);
  m.tick({}, 3000); m.take_outbox();
  report_reboot(m, "Bomba", false, 3100);
  assert_reboot(store, "pump_stopped");
  m.tick({}, 4000); m.take_outbox();
  report_reboot(m, "Z1", false, 4100);
  m.tick({}, 5000); m.take_outbox();
  Master boot(&store, nullptr, nullptr); boot.begin();
  CHECK(reboot_state(boot)["irrigation"]["interrupted_boot"].isNull());
}
TEST_CASE("riego reinicio: marca de admision del programa no demuestra actividad ni confirmacion") {
  RebootStore store;
  store.data["riego_run"] = R"({"v":1,"turns":[{"slot":"prog:z1:600","day":0}]})";
  Master boot(&store, nullptr, nullptr); boot.begin();
  CHECK(reboot_state(boot)["irrigation"]["interrupted_boot"].isNull());
}
