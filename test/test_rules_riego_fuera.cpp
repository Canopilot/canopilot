// Riego fuera de reglas: switch, dim o IR sobre una bomba o válvula de riego no se guarda ni se carga.
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "devices.h"
#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

struct RiegoStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    this->data[section] = value;
    return true;
  }
};

ApiResponse api(Master &m, const char *method, const char *path, const std::string &body, uint32_t now = 0) {
  return m.api(method, path, "", body, at(10, 0), now);
}

// Riego confirmado en el cuarto por defecto ("cuarto"): bomba, zona1 y flujo.
int confirm_riego(Master &m, uint32_t now_ms) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, now_ms);
  const std::string body = R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
    {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
    {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})";
  return api(m, "POST", "/cp/api/devices/confirm", body, now_ms).status;
}

// Potencia confirmada en el cuarto: extractor (switch) y luz (dim), para reglas que no son de riego.
int confirm_potencia(Master &m, uint32_t now_ms) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", true, now_ms);
  const std::string body = R"({"id":"cp-potencia","new_id":"potencia1","room":"cuarto","kind":"potencia","links":[
    {"entity":"switch/Extractor","key":"potencia1/extractor","role":"extractor"},
    {"entity":"light/Luz dim","key":"potencia1/luz","role":"luz"}]})";
  return api(m, "POST", "/cp/api/devices/confirm", body, now_ms).status;
}

bool reported(Master &m, const std::string &text) {
  for (const auto &e : m.config_errors()) {
    if (e.find(text) != std::string::npos) return true;
  }
  return false;
}

}  // namespace

TEST_CASE("riego fuera de reglas: switch o dim sobre bomba o valvula responden 400 y no guardan nada") {
  RiegoStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(confirm_riego(m, 1000), 200);

  const std::string sobre_bomba = R"({"rules":[{"id":"bomba-on","when":{"kind":"every","minutes":1},
    "do":[{"kind":"switch","output":"riego1/bomba","on":true}]}]})";
  const std::string pulso_zona = R"({"rules":[{"id":"pulso-zona","when":{"kind":"every","minutes":1},
    "do":[{"kind":"switch","output":"riego1/zona1","on":true,"minutes":5}]}]})";
  const std::string dim_zona = R"({"rules":[{"id":"dim-zona","when":{"kind":"every","minutes":1},
    "do":[{"kind":"dim","output":"riego1/zona1","percent":50}]}]})";

  const ApiResponse b = api(m, "POST", "/cp/api/rules", sobre_bomba, 1000);
  CHECK_EQ(b.status, 400);
  CHECK(b.body.find("el riego se maneja en Riego") != std::string::npos);
  CHECK_EQ(api(m, "POST", "/cp/api/rules", pulso_zona, 1000).status, 400);
  CHECK_EQ(api(m, "POST", "/cp/api/rules", dim_zona, 1000).status, 400);
  CHECK(store.data.count("rules") == 0);
}

TEST_CASE("riego fuera de reglas: IR sobre una salida de riego tambien responde 400 y no guarda nada") {
  RiegoStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(confirm_riego(m, 1000), 200);

  // Con el sobre_riego viejo (sólo SWITCH/DIM) este POST daba 200: una orden IR a una zona de riego pasaba.
  const std::string ir_zona = R"({"rules":[{"id":"ir-zona","when":{"kind":"every","minutes":1},
    "do":[{"kind":"ir","output":"riego1/zona1","mode":"cool","temp":24}]}]})";
  const ApiResponse r = api(m, "POST", "/cp/api/rules", ir_zona, 1000);
  CHECK_EQ(r.status, 400);
  CHECK(r.body.find("el riego se maneja en Riego") != std::string::npos);
  CHECK(store.data.count("rules") == 0);
}

TEST_CASE("riego fuera de reglas: al arrancar se descarta la accion de riego, la regla queda con el resto y el aviso va a config_errors") {
  RiegoStore store;
  {
    Master first(&store, nullptr, nullptr);
    first.begin();
    CHECK_EQ(confirm_riego(first, 1000), 200);
  }
  CHECK(store.data.count("devices") == 1);
  store.data["rules"] = R"({"rules":[{"id":"pre-luz","when":{"kind":"every","minutes":1},"do":[
    {"kind":"switch","output":"riego1/zona1","on":true,"minutes":5},
    {"kind":"switch","output":"potencia1/extractor","on":true,"minutes":5}]}]})";

  Master m(&store, nullptr, nullptr);
  m.begin();
  JsonDocument rules;
  deserializeJson(rules, api(m, "GET", "/cp/api/rules", "", 1000).body);
  CHECK_EQ(rules["rules"].size(), 1U);
  CHECK_EQ(rules["rules"][0]["do"].size(), 1U);
  CHECK(std::string(rules["rules"][0]["do"][0]["output"] | "") == "potencia1/extractor");
  CHECK(reported(m, "regla pre-luz: se quitó riego1/zona1; el riego se maneja en Riego"));
}

TEST_CASE("riego fuera de reglas: importar una config con accion de riego la descarta y avisa en config_errors") {
  RiegoStore origen_store;
  Master origen(&origen_store, nullptr, nullptr);
  origen.begin();
  CHECK_EQ(confirm_riego(origen, 1000), 200);

  JsonDocument backup;
  deserializeJson(backup, api(origen, "GET", "/cp/api/backup", "", 1000).body);
  JsonDocument rules;
  deserializeJson(rules, R"({"rules":[{"id":"pre-luz","when":{"kind":"every","minutes":1},"do":[
    {"kind":"irrigate","zone":1,"minutes":5},
    {"kind":"switch","output":"riego1/bomba","on":true,"minutes":5},
    {"kind":"switch","output":"potencia1/extractor","on":true,"minutes":5}]}]})");
  backup["config"]["rules"].set(rules.as<JsonObjectConst>());
  std::string body;
  serializeJson(backup, body);

  RiegoStore nueva_store;
  Master m(&nueva_store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(api(m, "POST", "/cp/api/backup", body, 1000).status, 200);
  JsonDocument listed;
  deserializeJson(listed, api(m, "GET", "/cp/api/rules", "", 1000).body);
  CHECK_EQ(listed["rules"][0]["do"].size(), 1U);
  CHECK(reported(m, "regla pre-luz: se quitó la acción regar; el riego se programa en Riego"));
  CHECK(reported(m, "regla pre-luz: se quitó riego1/bomba; el riego se maneja en Riego"));
}

TEST_CASE("riego fuera de reglas: una regla sobre otra salida sigue andando sin avisos") {
  RiegoStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(confirm_riego(m, 1000), 200);
  CHECK_EQ(confirm_potencia(m, 1000), 200);

  const std::string otra = R"({"rules":[{"id":"extractor","when":{"kind":"every","minutes":1},"do":[
    {"kind":"switch","output":"potencia1/extractor","on":true,"minutes":5},
    {"kind":"dim","output":"potencia1/luz","percent":50}]}]})";
  CHECK_EQ(api(m, "POST", "/cp/api/rules", otra, 1000).status, 200);
  JsonDocument listed;
  deserializeJson(listed, api(m, "GET", "/cp/api/rules", "", 1000).body);
  CHECK_EQ(listed["rules"][0]["do"].size(), 2U);
  CHECK(!reported(m, "se quitó"));
}
