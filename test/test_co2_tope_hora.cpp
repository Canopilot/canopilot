// Aviso «Tope de CO₂ por hora alcanzado»: el nodo corta la válvula solo al llegar a «CO2 tope por hora» y publica lo usado
// en la última hora; el master sólo avisa, una vez por episodio, y dice cuánta dosis queda. No cambia ninguna orden.
#include <ArduinoJson.h>

#include <map>
#include <string>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key]; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
struct Nodo {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  WallTime wall{cptest::at(10, 0)};
  uint32_t ms{1000};
  Nodo() {
    m.begin();
    CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})", wall, ms).status, 200);
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/salida1","role":""}]})", wall, ms).status, 200);
    m.take_outbox();
  }
  void tope(int s) {
    const std::string data = R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","value":)" + std::to_string(s) +
                             R"(,"min_value":"0","max_value":"3600","step":"1","mode":0,"uom":"s","entity_category":1})";
    m.on_esphome_event("pot1", SseEvent{"state", data, ""}, wall, ms);
  }
  void usado(int s) {
    const std::string data = R"({"id":"sensor/CO2 valvula ultima hora","name":"CO2 valvula ultima hora","value":)" + std::to_string(s) +
                             R"(,"state":")" + std::to_string(s) + R"( s","uom":"s"})";
    m.on_esphome_event("pot1", SseEvent{"state", data, ""}, wall, ms);
  }
  // Un minuto después, con lo usado en esa hora (el nodo lo publica cada 60 s).
  void minuto(int used) {
    ms += 60000;
    usado(used);
    m.tick(wall, ms);
  }
  std::string restante() {
    JsonDocument doc;
    deserializeJson(doc, m.api("GET", "/cp/api/devices", "", "", wall, ms).body);
    const auto v = doc["devices"][0]["co2_valve_left_s"];
    if (v.isUnbound()) return "sin campo";
    return std::to_string(v.as<int>());
  }
  size_t avisos() { return m.room().alerts().active().count("co2-tope-hora:pot1"); }
};
}  // namespace

TEST_CASE("co2-tope-hora: al llegar al tope avisa una sola vez por episodio y dice el tope") {
  Nodo t;
  t.tope(300);
  t.minuto(100);
  CHECK_EQ(t.avisos(), 0U);
  t.minuto(300);
  CHECK_EQ(t.avisos(), 1U);
  CHECK(t.avisos() == 1U && t.m.room().alerts().active().at("co2-tope-hora:pot1").text == "Tope de CO₂ por hora alcanzado (300 s)");
  const uint32_t desde = t.avisos() == 1U ? t.m.room().alerts().active().at("co2-tope-hora:pot1").at_ms : 0U;
  for (int i = 0; i < 5; ++i) t.minuto(300);  // sigue en el tope: no repite
  CHECK_EQ(t.m.room().alerts().active().at("co2-tope-hora:pot1").at_ms, desde);
}

TEST_CASE("co2-tope-hora: sin dato vigente o sin tope publicado no avisa") {
  Nodo t;
  t.minuto(500);  // sin tope publicado
  CHECK_EQ(t.avisos(), 0U);
  t.tope(300);
  t.ms += 200000;  // la lectura vence a los 3 min
  t.m.tick(t.wall, t.ms);
  CHECK_EQ(t.avisos(), 0U);
}

TEST_CASE("co2-tope-hora: al liberarse la mitad del tope el episodio termina y el siguiente avisa de nuevo") {
  Nodo t;
  t.tope(300);
  t.minuto(300);
  CHECK_EQ(t.avisos(), 1U);
  t.minuto(200);  // todavía sin saldo suficiente
  CHECK_EQ(t.avisos(), 1U);
  t.minuto(100);
  CHECK_EQ(t.avisos(), 0U);
  t.minuto(300);
  CHECK_EQ(t.avisos(), 1U);
}

TEST_CASE("co2-tope-hora: la API dice cuánta dosis queda") {
  Nodo t;
  CHECK_EQ(t.restante(), "sin campo");
  t.tope(300);
  t.usado(120);
  CHECK_EQ(t.restante(), "180");
  t.usado(400);
  CHECK_EQ(t.restante(), "0");
  t.ms += 181000;
  CHECK_EQ(t.restante(), "sin campo");
}
