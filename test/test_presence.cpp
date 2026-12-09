#include <map>
#include <ArduinoJson.h>
#include "configured_store.h"
#include "master.h"
#include "fakes.h"
#include "harness.h"

namespace {
struct ShortcutStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = data.find(section);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    data[section] = value;
    return true;
  }
};
JsonDocument shortcut(cp::Master &m, const cp::WallTime &wall, uint32_t now) {
  JsonDocument doc;
  const auto response = m.api("GET", "/cp/api/state", "", "", wall, now);
  CHECK_EQ(response.status, 200);
  CHECK(!deserializeJson(doc, response.body));
  JsonDocument result; result.set(doc["shortcut"]); return result;
}
void configure(cp::Master &m, int minutes) {
  const std::string body = R"({"shortcuts":[{"id":"presencia","name":"Estoy en la sala","minutes":)" +
      std::to_string(minutes) + R"(,"actions":[{"target":"co2","do":"off"}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/shortcuts", "", body, cptest::at(10,0), 0).status,200);
}
}

TEST_CASE("atajos: el de fábrica guardado como «Estoy en el cuarto» arranca como «Estoy en la sala»; uno renombrado queda") {
  ShortcutStore store;
  // 10 minutos y no los 15 de fábrica: el de fábrica tal cual se oculta en una sala sin CO₂ y no se vería.
  store.data["shortcuts"] = R"({"shortcuts":[{"id":"presencia","name":"Estoy en el cuarto","minutes":10,"actions":[{"target":"co2","do":"off"}]},)"
                            R"({"id":"otro","name":"Estoy en el cuarto","minutes":5,"actions":[{"target":"co2","do":"off"}]}]})";
  cp::Master m(&store, nullptr, nullptr);
  m.begin();
  const auto response = m.api("GET", "/cp/api/shortcuts", "", "", cptest::at(10, 0), 0);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  CHECK_EQ(doc["shortcuts"][0]["name"].as<std::string>(), std::string("Estoy en la sala"));
  CHECK_EQ(doc["shortcuts"][1]["name"].as<std::string>(), std::string("Estoy en el cuarto"));
}

TEST_CASE("atajos: vencimiento confirmado no revive al perder hora ni reiniciar") {
  ShortcutStore store;
  cp::Master m(&store, nullptr, nullptr);
  m.begin();
  configure(m, 1);
  CHECK_EQ(m.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", cptest::at(10,0), 1000).status,200);
  CHECK(!shortcut(m, cptest::at(10,1), 2000)["active"].as<bool>());
  CHECK(!shortcut(m, cptest::no_time(), 3000)["active"].as<bool>());
  cp::Master reboot(&store,nullptr,nullptr);
  reboot.begin();
  CHECK(!shortcut(reboot,cptest::no_time(),0)["active"].as<bool>());
}

TEST_CASE("atajos: reboot sin hora retiene pausa y restante desconocido") {
  ShortcutStore store;
  cp::Master m(&store, nullptr, nullptr);
  m.begin();
  configure(m, 2);
  CHECK_EQ(m.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", cptest::at(10,0), 1000).status,200);
  cp::Master reboot(&store,nullptr,nullptr);
  reboot.begin();
  const auto initial=shortcut(reboot,cptest::no_time(),0);
  CHECK(initial["active"].as<bool>());
  CHECK(initial["remaining_s"].isNull());
  const auto still=shortcut(reboot,cptest::no_time(),600000);
  CHECK(still["active"].as<bool>());
  CHECK(still["remaining_s"].isNull());
  CHECK_EQ(shortcut(reboot,cptest::at(10,1),601000)["remaining_s"].as<int>(),60);
  CHECK(!shortcut(reboot,cptest::at(10,2),661000)["active"].as<bool>());
}

TEST_CASE("atajos: el snapshot activo conserva el icono elegido después de reiniciar") {
  ShortcutStore store;
  cp::Master m(&store, nullptr, nullptr);
  m.begin();
  const auto wall = cptest::at(10, 0);
  const auto body = R"({"shortcuts":[{"id":"presencia","name":"Estoy en la sala","minutes":2,"actions":[{"target":"co2","do":"off"}],"icon":"mano"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/shortcuts", "", body, wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", wall, 1000).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/shortcuts", "", R"({"shortcuts":[]})", wall, 1000).status, 200);
  cp::Master reboot(&store, nullptr, nullptr);
  reboot.begin();
  const auto active = shortcut(reboot, wall, 0);
  CHECK(active["active"].as<bool>());
  CHECK_EQ(active["icon"].as<std::string>(), std::string("mano"));
}

TEST_CASE("atajos: ultimo segundo activo sin hora no inventa restante y uptime vence definitivamente") {
  ShortcutStore store;
  cp::Master m(&store, nullptr, nullptr);
  m.begin();
  configure(m, 1);
  CHECK_EQ(m.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", cptest::at(10,0), 1000).status,200);
  const auto last=shortcut(m,cptest::no_time(),60500);
  CHECK(last["active"].as<bool>());
  CHECK(last["remaining_s"].isNull());
  CHECK(!shortcut(m,cptest::no_time(),61000)["active"].as<bool>());
  CHECK(!shortcut(m,cptest::at(10,0),62000)["active"].as<bool>());
}
