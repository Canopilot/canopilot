#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include <map>
#include <string>
using namespace cp;
namespace {
struct CausaStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true; }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
struct BancoCo2 {
  CausaStore store; cptest::FakeLog log; Master master{&store, &log, nullptr};
  WallTime wall{cptest::at(10, 0)}; uint32_t ms{1000};
  BancoCo2() { master.begin(); }
  ApiResponse post(const std::string &path, const std::string &body) { return master.api("POST", "/cp/api/" + path, "", body, wall, ms); }
};
int valve_offs(std::vector<HttpRequest> v, bool *sealed = nullptr) {
  int n = 0;
  for (auto &r : v) if (r.output == "p/valvula" && r.purpose == HttpRequest::Purpose::COMMAND && !r.energizes) {
    n++; if (sealed) *sealed = r.command.shortcut != nullptr; }
  return n;
}
}  // namespace
TEST_CASE("causa: Stop en el mismo tick no tira de la cola el OFF de la valvula de CO2") {
  BancoCo2 b;
  CHECK_EQ(b.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  b.master.on_esphome_event("p", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, b.wall, b.ms);
  CHECK_EQ(b.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Valvula CO2","key":"p/valvula","role":"co2_valvula"},{"entity":"sensor/CO2","key":"p/co2","role":""}]})").status, 200);
  b.master.take_outbox();
  b.master.room().on_device_state("p/valvula", true, b.wall, b.ms);
  CHECK_EQ(b.post("shortcut", R"({"id":"presencia"})").status, 200);
  b.ms += 300;
  CHECK_EQ(b.post("shortcut/stop", "{}").status, 200);
  // El OFF de CO2 ya decidido sale aunque el atajo termine antes de vaciar la cola.
  bool sellada = false;
  CHECK_EQ(valve_offs(b.master.take_outbox(), &sellada), 1);
}
