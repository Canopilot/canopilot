#include <map>
#include <set>
#include <ArduinoJson.h>
#include "config_json.h"
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
using cptest::at;
namespace {
struct GroupStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
ApiResponse group_request(Master &m, const char *method, const char *path, const std::string &body = "") {
  return m.api(method, path, "", body, at(10, 0), 1000);
}
void group_device(Master &m, const char *id, const char *label = "Far Red", const char *role = "otro",
                  const char *room = "cuarto") {
  const std::string host = "192.0.2." + std::to_string(20 + m.registry().devices().size());
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, host, id));
  if (std::string(room) != "cuarto") {
    EntityLink link{"switch/Salida", std::string(id) + "/rele", role}; link.label = label;
    CHECK(m.registry().confirm(id, id, room, "potencia", {link}));
    return;
  }
  JsonDocument body; body["id"] = id; body["kind"] = "potencia";
  auto l = body["links"].add<JsonObject>();
  l["entity"] = "switch/Salida"; l["key"] = std::string(id) + "/rele"; l["role"] = role; l["label"] = label;
  std::string json; serializeJson(body, json);
  CHECK_EQ(group_request(m, "POST", "/cp/api/devices/confirm", json).status, 200);
}
const char *group_rule = R"({"rules":[{"id":"far-red","when":{"kind":"time","at":"10:01"},"do":[{"kind":"switch","group":"Far Red","on":true,"minutes":2}]}]})";
std::set<std::string> group_commands(Master &m, bool on) {
  std::set<std::string> keys;
  for (const auto &r : m.take_outbox())
    if (r.purpose == HttpRequest::Purpose::COMMAND && r.path.find(on ? "turn_on" : "turn_off") != std::string::npos)
      keys.insert(r.output);
  return keys;
}
}

TEST_CASE("grupos Otro: alta exige titulo y acepta switches y luces sin controlador") {
  GroupStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK(known_output_role("otro"));
  for (const auto variable : {Variable::TEMP, Variable::RH, Variable::VPD, Variable::CO2, Variable::LUX})
    CHECK(role_effect("otro", variable) == RoleEffect::NONE);
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.21", "pot"));
  for (const auto *entity : {"switch/Salida 1", "light/Luces dim"}) {
    JsonDocument body; body["id"] = "pot"; body["kind"] = "potencia";
    auto l = body["links"].add<JsonObject>();
    l["entity"] = entity; l["key"] = "pot/rele"; l["role"] = "otro";
    for (const auto *title : {"", " \t "}) {
      l["label"] = title; std::string json; serializeJson(body, json);
      CHECK_EQ(group_request(m, "POST", "/cp/api/devices/confirm", json).status, 400);
    }
    l["label"] = "Far Red"; std::string json; serializeJson(body, json);
    CHECK_EQ(group_request(m, "POST", "/cp/api/devices/confirm", json).status, 200);
  }
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.22", "riego"));
  CHECK_EQ(group_request(m, "POST", "/cp/api/devices/confirm", R"({"id":"riego","kind":"riego","links":[{"entity":"switch/Salida 1","key":"riego/rele","role":"otro","label":"Far Red"}]})").status, 200);
  const char *controller = R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima"]},"targets":[],"band":5,"outputs":[{"role":"otro","direction":"lowers"}]}]})";
  const auto rejected = group_request(m, "POST", "/cp/api/controllers", controller);
  CHECK_EQ(rejected.status, 400);
  if (rejected.body.find("otro") == std::string::npos)
    cptest::report(__FILE__, __LINE__, "rechazo inesperado: " + rejected.body);
}

TEST_CASE("grupos Otro: valida grupo vacio y guarda titulo sin claves incluso tras reiniciar") {
  GroupStore store; Master m(&store, nullptr, nullptr); m.begin();
  const auto absent = group_request(m, "POST", "/cp/api/rules", group_rule);
  CHECK_EQ(absent.status, 400);
  CHECK(absent.body.find("Far Red") != std::string::npos);
  group_device(m, "a"); group_device(m, "b");
  CHECK_EQ(group_request(m, "POST", "/cp/api/rules", group_rule).status, 200);
  JsonDocument saved; CHECK(!deserializeJson(saved, group_request(m, "GET", "/cp/api/rules").body));
  CHECK_EQ(saved["rules"][0]["do"][0]["group"].as<std::string>(), std::string("Far Red"));
  CHECK(saved["rules"][0]["do"][0]["output"].isUnbound());
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  JsonDocument restored; CHECK(!deserializeJson(restored, group_request(reboot, "GET", "/cp/api/rules").body));
  CHECK_EQ(restored["rules"][0]["do"][0]["group"].as<std::string>(), std::string("Far Red"));
  CHECK_EQ(group_request(m, "POST", "/cp/api/devices/remove", R"({"id":"a"})").status, 200);
  CHECK_EQ(group_request(m, "POST", "/cp/api/devices/remove", R"({"id":"b"})").status, 200);
  const auto emptied = group_request(m, "POST", "/cp/api/rules", group_rule);
  CHECK_EQ(emptied.status, 400);
  CHECK(emptied.body.find("Far Red") != std::string::npos);
}

TEST_CASE("grupos Otro: expande miembros actuales, incorpora nuevos y conserva plazo y manual") {
  GroupStore store; Master m(&store, nullptr, nullptr); m.begin();
  group_device(m, "a"); group_device(m, "b");
  group_device(m, "otro-titulo", "UV"); group_device(m, "otro-rol", "Far Red", "extractor");
  group_device(m, "otro-cuarto", "Far Red", "otro", "afuera");
  CHECK_EQ(group_request(m, "POST", "/cp/api/rules", group_rule).status, 200);
  group_device(m, "c");  // Sin volver a guardar la regla.
  CHECK_EQ(group_request(m, "POST", "/cp/api/manual", R"({"output":"b/rele","on":false,"minutes":10})").status, 200);
  m.tick(at(10, 0), 1000); m.take_outbox();
  m.tick(at(10, 1), 61000);
  CHECK(group_commands(m, true) == std::set<std::string>({"a/rele", "c/rele"}));
  m.tick(at(10, 3, 1), 182000);
  const auto off = group_commands(m, false);
  CHECK(off.count("a/rele")); CHECK(off.count("c/rele"));
}

TEST_CASE("grupos Otro: no colisiona con output literal y solo se admite en prender apagar") {
  for (const auto *fragment : {
      R"("when":{"kind":"device","group":"Far Red","output":"a/rele","state":"on"},"do":[{"kind":"notify","text":"x"}])",
      R"("when":{"kind":"time","at":"10:01"},"if":[{"kind":"device","group":"Far Red","output":"a/rele","on":true}],"do":[{"kind":"notify","text":"x"}])",
      R"("when":{"kind":"time","at":"10:01"},"do":[{"kind":"dim","group":"Far Red","output":"a/rele","percent":50}])",
      R"("when":{"kind":"time","at":"10:01"},"do":[{"kind":"switch","group":"Far Red","output":"a/rele","on":true}])",
      R"("when":{"kind":"time","at":"10:01"},"do":[{"kind":"switch","group":"   ","on":true}])"}) {
    JsonDocument doc; std::vector<Rule> rules; std::string error;
    CHECK(!deserializeJson(doc, std::string("{\"rules\":[{\"id\":\"x\",") + fragment + "}]}"));
    CHECK(!read_rules(doc.as<JsonObjectConst>(), rules, error));
  }
}

TEST_CASE("grupos Otro: titulo con barra y largo no se interpreta como clave de salida") {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, R"({"rules":[{"id":"x","when":{"kind":"time","at":"10:01"},"do":[{"kind":"switch","group":"a/rele","on":true},{"kind":"switch","output":"a/rele","on":false}]}]})"));
  std::vector<Rule> rules; std::string error;
  CHECK(read_rules(doc.as<JsonObjectConst>(), rules, error));
  JsonDocument out; write_rules(out.to<JsonObject>(), rules);
  CHECK_EQ(out["rules"][0]["do"][0]["group"].as<std::string>(), std::string("a/rele"));
  CHECK(out["rules"][0]["do"][0]["output"].isUnbound());
  CHECK_EQ(out["rules"][0]["do"][1]["output"].as<std::string>(), std::string("a/rele"));
  doc["rules"][0]["do"][0]["group"] = std::string(128, 'x');
  CHECK(read_rules(doc.as<JsonObjectConst>(), rules, error));
  doc["rules"][0]["do"][0]["group"] = std::string(129, 'x');
  CHECK(!read_rules(doc.as<JsonObjectConst>(), rules, error));
}
