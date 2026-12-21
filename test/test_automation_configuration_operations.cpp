#include <ArduinoJson.h>
#include <map>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
using namespace cp;
namespace {
struct RecordingStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data; std::vector<std::string> writes; bool fail{false};
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    writes.push_back(key); if (fail) return false; data[key] = value; return true;
  }
};
JsonDocument parse(const std::string &s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
ApiResponse post(Master &m, const char *path, const std::string &body) {
  return m.api("POST", std::string("/cp/api/") + path, "", body, cptest::at(10, 0), 1000);
}
std::string get(Master &m, const char *path) {
  return m.api("GET", std::string("/cp/api/") + path, "", "", cptest::at(10, 0), 1000).body;
}
const char *rules = R"({"rules":[{"id":"r","name":"Aviso","when":{"kind":"every","minutes":1},"do":[{"kind":"notify","text":"revisar"}]}]})";
const char *tasks = R"({"tasks":[{"id":"t","name":"Ventilar","path":"manual","body":{"output":"p/fan","on":true,"minutes":2}}]})";
const char *shortcuts = R"({"shortcuts":[{"id":"s","name":"Pausa","minutes":5,"actions":[{"target":"co2","do":"off"}]}]})";
}
TEST_CASE("automation operations: guardar rechazar fallo Store y reboot conserva politicas distintas") {
  struct Op { const char *path; const char *seed; const char *change; const char *bad; bool rollback; };
  const Op ops[] = {
    {"rules", rules, R"({"rules":[]})", R"({"rules":false})", false},
    {"rules/enable", rules, R"({"id":"r","on":false})", R"({"id":"r","on":"false"})", false},
    {"tasks", tasks, R"({"tasks":[]})", R"({"tasks":false})", true},
    {"shortcuts", shortcuts, R"({"shortcuts":[]})", R"({"shortcuts":false})", false},
  };
  for (const auto &op : ops) for (bool bundle : {false, true}) for (bool fail : {false, true}) {
    RecordingStore store; Master initial(&store, nullptr, nullptr); initial.begin();
    const char *section = std::string(op.path) == "rules/enable" ? "rules" : op.path;
    CHECK_EQ(post(initial, section, op.seed).status, 200);
    if (bundle) store.data["config"] = get(initial, "backup");
    Master m(&store, nullptr, nullptr); m.begin(); auto before = get(m, section); store.writes.clear();
    CHECK_EQ(post(m, op.path, op.bad).status, 400); CHECK_EQ(get(m, section), before); CHECK(store.writes.empty());
    store.fail = fail; auto response = post(m, op.path, op.change);
    CHECK_EQ(response.status, fail ? (op.rollback ? 503 : 500) : 200);
    if (fail) CHECK_EQ(parse(response.body)["error"].as<std::string>(), op.rollback ? "no se pudieron guardar las tareas"
                                                                 : std::string("Aplicado, pero no se pudo guardar ") + section + ": rige hasta que el master reinicie");
    CHECK_EQ(store.writes.size(), 1U); CHECK_EQ(store.writes[0], bundle ? "config" : section);
    auto after = get(m, section); CHECK_EQ(after == before, fail && op.rollback);
    if (!fail && op.rollback) CHECK_EQ(parse(response.body)["tasks"].size(), 0U);
    Master reboot(&store, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, section), fail ? before : after);
    // Guardar configuración no ejecuta una tarea ni un atajo.
    CHECK(m.take_outbox().empty()); CHECK(m.take_mqtt_outbox().empty());
    CHECK(parse(get(m, "state"))["shortcut"]["active"] == false);
  }
}
TEST_CASE("automation operations: editar y borrar atajo activo conserva copia y registro de ejecucion") {
  for (bool bundle : {false, true}) for (bool fail : {false, true}) {
    RecordingStore store; Master initial(&store, nullptr, nullptr); initial.begin();
    CHECK_EQ(post(initial, "shortcuts", shortcuts).status, 200);
    if (bundle) store.data["config"] = get(initial, "backup");
    Master m(&store, nullptr, nullptr); m.begin();
    CHECK_EQ(post(m, "shortcut", R"({"id":"s"})").status, 200);
    auto execution = store.data["shortcut"]; auto active = parse(get(m, "state"));
    std::string old_active; serializeJson(active["shortcut"], old_active);
    for (const char *edit : {R"({"shortcuts":[{"id":"s","name":"Nuevo","minutes":20,"actions":[{"target":"luz","do":"level","percent":10}]}]})", R"({"shortcuts":[]})"}) {
      store.writes.clear(); store.fail = fail;
      CHECK_EQ(post(m, "shortcuts", edit).status, fail ? 500 : 200);
      CHECK_EQ(store.writes.size(), 1U); CHECK_EQ(store.writes[0], bundle ? "config" : "shortcuts");
      CHECK_EQ(store.data["shortcut"], execution);
      auto state = parse(get(m, "state")); std::string current; serializeJson(state["shortcut"], current);
      CHECK_EQ(current, old_active);
      Master reboot(&store, nullptr, nullptr); reboot.begin();
      auto restarted = parse(get(reboot, "state")); current.clear(); serializeJson(restarted["shortcut"], current);
      CHECK_EQ(current, old_active);
    }
    store.fail = false;
    CHECK_EQ(post(m, "shortcut/stop", "{}").status, 200);
    CHECK(parse(get(m, "state"))["shortcut"]["active"] == false);
  }
}
