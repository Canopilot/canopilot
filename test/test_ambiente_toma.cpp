// Qué salidas regula de verdad cada ambiente lo sabe el master. /state lo publica
// en cada controlador como `takes` (rol -> claves que toma, con `keys` y sin el aire del módulo), y Estado y Control
// leen eso en vez de derivarlo cada uno por su cuenta.
#include <ArduinoJson.h>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
void equipos(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "clima", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"clima","room":"cuarto","kind":"clima","links":[
    {"entity":"sensor/A Humidity","key":"sht-a/rh"}]})", at(10, 0), 0).status, 200);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "pot", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"pot","room":"cuarto","kind":"potencia","links":[
    {"entity":"switch/Salida 1","key":"pot/s1","role":"humidificador"},
    {"entity":"switch/Salida 2","key":"pot/s2","role":"humidificador"}]})", at(10, 0), 0).status, 200);
}
std::string ambiente(const std::string &salidas) {
  return std::string(R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["sht-a"]},)"
                     R"("targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":)") + salidas + "}]}";
}
JsonDocument estado(Master &m) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/state", "", "", at(10, 1), 2000).body));
  return doc;
}
}  // namespace

TEST_CASE("takes: sin keys el ambiente toma todas las salidas del rol; un rol sin salidas va vacío") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  equipos(m);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "",
                 ambiente(R"([{"role":"humidificador","direction":"raises"},{"role":"deshumidificador","direction":"lowers"}])"),
                 at(10, 0), 0).status, 200);
  m.tick(at(10, 1), 1000);
  const auto doc = estado(m);
  JsonObjectConst takes = doc["controllers"][0]["takes"];
  CHECK(!takes.isNull());
  CHECK_EQ(takes["humidificador"].size(), 2U);
  CHECK_EQ(takes["humidificador"][0].as<std::string>(), std::string("pot/s1"));
  CHECK_EQ(takes["humidificador"][1].as<std::string>(), std::string("pot/s2"));
  CHECK(takes["deshumidificador"].is<JsonArrayConst>());
  CHECK_EQ(takes["deshumidificador"].size(), 0U);
}

TEST_CASE("takes: con keys el ambiente toma sólo esas claves del rol") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  equipos(m);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "",
                 ambiente(R"([{"role":"humidificador","direction":"raises","keys":["pot/s2"]}])"), at(10, 0), 0).status, 200);
  m.tick(at(10, 1), 1000);
  const auto doc = estado(m);
  JsonObjectConst takes = doc["controllers"][0]["takes"];
  CHECK_EQ(takes["humidificador"].size(), 1U);
  CHECK_EQ(takes["humidificador"][0].as<std::string>(), std::string("pot/s2"));
}
