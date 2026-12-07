#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "master.h"
using namespace cp;
using cptest::at;
namespace {
const char *rule = R"({"rules":[{"id":"fixture","when":{"kind":"light","light":"on"},"do":[{"kind":"notify","text":"fixture"}]}]})";
ApiResponse save(Master &m, JsonDocument &doc) { std::string body; serializeJson(doc, body); return m.api("POST", "/cp/api/rules", "", body, at(10, 0), 1000); }
std::string saved(Master &m) { return m.api("GET", "/cp/api/rules", "", "", at(10, 0), 1000).body; }
}

TEST_CASE("tipos en reglas: on mal tipado no cambia silenciosamente condiciones lights o device") {
  for (const char *kind : {"lights", "device"}) {
    for (const char *bad : {R"("false")", "null", "1", "{}", "[]"}) {
      Master m(nullptr, nullptr, nullptr); m.begin(); JsonDocument doc, value;
      CHECK(!deserializeJson(doc, rule)); CHECK_EQ(save(m, doc).status, 200);
      const auto before = saved(m);
      JsonObject c = doc["rules"][0]["if"].to<JsonArray>().add<JsonObject>();
      c["kind"] = kind; if (std::string(kind) == "device") c["output"] = "fixture/r1";
      CHECK(!deserializeJson(value, bad)); c["on"].set(value);
      CHECK_EQ(save(m, doc).status, 400);
      CHECK_EQ(saved(m), before);
    }
  }
}

TEST_CASE("tipos en reglas: if presente y no array no elimina condiciones al guardar") {
  for (const char *bad : {"null", R"("texto")", "true", "1", "{}"}) {
    Master m(nullptr, nullptr, nullptr); m.begin(); JsonDocument doc, value;
    CHECK(!deserializeJson(doc, rule));
    JsonObject c = doc["rules"][0]["if"].to<JsonArray>().add<JsonObject>(); c["kind"] = "lights"; c["on"] = false;
    CHECK_EQ(save(m, doc).status, 200); const auto before = saved(m);
    CHECK(!deserializeJson(value, bad)); doc["rules"][0]["if"].set(value);
    CHECK_EQ(save(m, doc).status, 400);
    CHECK_EQ(saved(m), before);
  }
}

TEST_CASE("tipos en reglas: defaults omitidos y booleanos validos conservan el contrato") {
  Master m(nullptr, nullptr, nullptr); m.begin(); JsonDocument doc;
  CHECK(!deserializeJson(doc, rule)); CHECK_EQ(save(m, doc).status, 200);
  auto conditions = doc["rules"][0]["if"].to<JsonArray>();
  JsonObject a = conditions.add<JsonObject>(); a["kind"] = "lights";
  JsonObject b = conditions.add<JsonObject>(); b["kind"] = "device"; b["output"] = "fixture/r1"; b["on"] = false;
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.40", "cp-fixture", true, 1000);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"cp-fixture","new_id":"fixture","room":"cuarto","kind":"potencia","links":[{"entity":"switch/R1","key":"fixture/r1","role":"r1"}]})", at(10, 0), 1000).status, 200);
  CHECK_EQ(save(m, doc).status, 200);
  CHECK(!deserializeJson(doc, saved(m)));
  CHECK(doc["rules"][0]["if"][0]["on"].as<bool>());
  CHECK(!doc["rules"][0]["if"][1]["on"].as<bool>());
}

namespace {
// Regla fixture con una sola condición de día; el cuerpo es el que llega a POST /cp/api/rules.
std::string rule_with_if(const std::string &condition) {
  return std::string(R"({"rules":[{"id":"fixture","when":{"kind":"light","light":"on"},"if":[)") + condition +
         R"(],"do":[{"kind":"notify","text":"fixture"}]}]})";
}
}  // namespace

TEST_CASE("condicion de dia del ciclo o de la fase se guarda y vuelve igual") {
  for (const char *condition : {R"({"kind":"day","of":"cycle","from":5,"to":10})", R"({"kind":"day","of":"phase","from":3})",
                                R"({"kind":"day","of":"cycle","to":7})", R"({"kind":"day","of":"cycle","from":1})",
                                R"({"kind":"day","of":"phase","to":999})", R"({"kind":"day","of":"cycle","from":1,"to":999})"}) {
    Master m(nullptr, nullptr, nullptr); m.begin();
    CHECK_EQ(m.api("POST", "/cp/api/rules", "", rule_with_if(condition), at(10, 0), 1000).status, 200);
  }
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/rules", "", rule_with_if(R"({"kind":"day","of":"cycle","from":5,"to":10})"), at(10, 0), 1000).status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, saved(m)));
  CHECK_EQ(std::string(doc["rules"][0]["if"][0]["kind"]), "day");
  CHECK_EQ(std::string(doc["rules"][0]["if"][0]["of"]), "cycle");
  CHECK_EQ(doc["rules"][0]["if"][0]["from"].as<int>(), 5);
  CHECK_EQ(doc["rules"][0]["if"][0]["to"].as<int>(), 10);
}

TEST_CASE("dia fuera de 1-999, sin limites, sin cuenta o desde mayor que hasta se rechaza al guardar") {
  for (const char *condition : {R"({"kind":"day","of":"cycle","from":0})", R"({"kind":"day","of":"cycle","to":1000})",
                                R"({"kind":"day","of":"phase","from":-1})", R"({"kind":"day","of":"cycle"})",
                                R"({"kind":"day","of":"cycle","from":10,"to":5})", R"({"kind":"day","of":"cycle","from":2.5})",
                                R"({"kind":"day","of":"cycle","from":"5"})", R"({"kind":"day","of":"mes","from":5})",
                                R"({"kind":"day","from":5})"}) {
    Master m(nullptr, nullptr, nullptr); m.begin();
    const std::string before = saved(m);
    CHECK_EQ(m.api("POST", "/cp/api/rules", "", rule_with_if(condition), at(10, 0), 1000).status, 400);
    CHECK_EQ(saved(m), before);
  }
}
