#include <ArduinoJson.h>
#include <map>
#include "configured_store.h"
#include "harness.h"
#include "master.h"
using namespace cp;
namespace {
struct ArchiveStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
ApiResponse call(Master &m, const char *method, const char *path, const char *body = "") {
  return m.api(method, std::string("/cp/api/") + path, "", body, {}, 1000);
}
JsonDocument json(const ApiResponse &r) { JsonDocument d; CHECK(!deserializeJson(d, r.body)); return d; }
void setup(Master &m) {
  m.begin();
  CHECK_EQ(call(m, "POST", "devices/add", R"({"id":"old","driver":"esphome","host":"192.0.2.1"})").status, 200);
  CHECK_EQ(call(m, "POST", "devices/confirm", R"({"id":"old","label":"Tablero","links":[{"entity":"switch/S","key":"old/out","role":"extractor","label":"Salida","dimmable":false},{"entity":"sensor/T","key":"p/temp"}]})").status, 200);
}
}
TEST_CASE("output archive: baja conserva propuesta por identidad o endpoint sin aplicar ni incluir sensores") {
  ArchiveStore store; Master m(&store, nullptr, nullptr); setup(m);
  CHECK_EQ(call(m, "POST", "devices/remove", R"({"id":"old"})").status, 200);
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  CHECK_EQ(call(reboot, "POST", "devices/add", R"({"id":"replacement","driver":"esphome","host":"192.0.2.1"})").status, 200);
  auto response = json(call(reboot, "GET", "devices"));
  auto proposal = response["devices"][0]["restore_outputs"][0];
  CHECK_EQ(proposal["id"].as<std::string>(), "old");
  CHECK_EQ(proposal["links"].size(), 1U);
  CHECK_EQ(proposal["links"][0]["role"].as<std::string>(), "extractor");
  CHECK_EQ(proposal["links"][0]["label"].as<std::string>(), "Salida");
  CHECK(!proposal["links"][0]["dimmable"].as<bool>());
  CHECK(reboot.registry().find("replacement")->links.empty());
  CHECK(reboot.registry().find("replacement")->status == DeviceStatus::NEW);
  CHECK_EQ(call(reboot, "POST", "devices/add", R"({"id":"old","driver":"esphome","host":"192.0.2.2"})").status, 200);
  CHECK_EQ(call(reboot, "POST", "devices/add", R"({"id":"unrelated","driver":"esphome","host":"192.0.2.3"})").status, 200);
  response = json(call(reboot, "GET", "devices"));
  CHECK_EQ(response["devices"][1]["restore_outputs"].size(), 1U);
  CHECK_EQ(response["devices"][2]["restore_outputs"].size(), 0U);
  auto backup = json(call(reboot, "GET", "backup"));
  CHECK_EQ(backup["config"]["devices"]["archived_outputs"].size(), 1U);
}
TEST_CASE("output archive: impacto nombra tareas y atajos por destino de rol") {
  ArchiveStore store; Master m(&store, nullptr, nullptr); setup(m);
  CHECK_EQ(call(m, "POST", "tasks", R"({"tasks":[{"id":"t","name":"Ventilar","path":"manual","body":{"output":"old/out","on":true,"minutes":1}}]})").status, 200);
  CHECK_EQ(call(m, "POST", "shortcuts", R"({"shortcuts":[{"id":"s","name":"Pausa aire","minutes":10,"actions":[{"target":"extractor","do":"off"}]}]})").status, 200);
  auto response = json(call(m, "GET", "devices"));
  auto impact = response["devices"][0]["remove_impact"];
  CHECK_EQ(impact["tasks"][0]["name"].as<std::string>(), "Ventilar");
  CHECK_EQ(impact["shortcuts"][0]["name"].as<std::string>(), "Pausa aire");
}
TEST_CASE("output archive: no usar persiste como decision explicita y rechaza tipos ambiguos") {
  ArchiveStore store; Master m(&store, nullptr, nullptr); setup(m);
  CHECK_EQ(call(m, "POST", "devices/confirm", R"({"id":"old","links":[{"entity":"switch/S","key":"old/out","role":"","no_use":true}]})").status, 200);
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  CHECK(json(call(reboot, "GET", "devices"))["devices"][0]["links"][0]["no_use"].as<bool>());
  CHECK_EQ(call(reboot, "POST", "devices/confirm", R"({"id":"old","links":[{"entity":"switch/S","key":"old/out","no_use":"true"}]})").status, 400);
}
