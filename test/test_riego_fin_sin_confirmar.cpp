// Riego sin confirmación de fin del nodo, y límite de riego que el nodo pierde al reaparecer.
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;
using cptest::at;

namespace {

struct MemoryStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};

JsonDocument parse_json(const std::string &body) {
  JsonDocument doc;
  deserializeJson(doc, body);
  return doc;
}

void confirm_riego(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
        {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
        {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
        {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})",
        at(10, 0), 0);
}

// Riego manual de 120 s en la zona 1: el nodo contesta hasta t=30 s. Devuelve (válvula, bomba).
std::pair<std::string, std::string> regar_hasta_30s(Master &m) {
  const auto now = at(10, 0);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":120})", now, 0).status, 200);
  m.tick(now, 0);
  const auto config = m.room().irrigation().config();
  const std::string valve = config.zone_valves.empty() ? std::string() : config.zone_valves[0];
  m.room().on_device_state(valve, true, now, 100);
  m.tick(now, 1000);
  m.room().on_device_state(config.pump, true, now, 1100);
  m.tick(now, 1200);
  m.room().on_device_state(valve, true, now, 30000);
  m.room().on_device_state(config.pump, true, now, 30000);
  m.tick(now, 30000);
  m.tick(now, 100000);
  return {valve, config.pump};
}

JsonDocument estado(Master &m, uint32_t ms) { return parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), ms).body); }

}  // namespace

// Con el nodo callado desde t=30 s, el riego manual de 120 s termina por reloj en t=121 s y el nodo no confirma el apagado.
// Esperado: no es «hecho» (completed:false); tras el plazo, uncertain:true, effective_s:null, effective_max_s ~29 (lo
// transcurrido hasta el último contacto), interrupted:true, y today_zones[0].s = 0.
TEST_CASE("riego: nodo callado en un riego manual, fin sin confirmar = interrumpido, efectivo incierto, no suma") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  regar_hasta_30s(m);
  const auto now = at(10, 0);
  m.tick(now, 121000);
  m.tick(now, 122000);
  {
    const auto st = estado(m, 122000);
    // Ya cumplió su tiempo por reloj y espera el apagado: el caso en que el código viejo decía «hecho».
    CHECK_EQ(std::string(st["irrigation"]["stage"].as<const char *>()), std::string("pump_stopped"));
    const auto run = st["irrigation"]["today"][0];
    CHECK(!run["completed"].as<bool>());
    CHECK(!run["uncertain"].as<bool>());
  }
  m.tick(now, 260000);
  const auto st = estado(m, 260000);
  const auto run = st["irrigation"]["today"][0];
  CHECK(run["uncertain"].as<bool>());
  CHECK(run["effective_s"].isNull());
  CHECK(run["effective_ml"].isNull());
  CHECK(run["interrupted"].as<bool>());
  CHECK(!run["completed"].as<bool>());
  CHECK_NEAR(run["effective_max_s"].as<double>(), 29.0, 1.5);
  CHECK_NEAR(st["irrigation"]["today_zones"][0]["s"].as<double>(), 0.0, .01);
}

// Con el cierre confirmado (bomba y válvula observadas apagadas) el mismo riego sí es «hecho» con 120 s.
TEST_CASE("riego: con el fin confirmado por el nodo el riego sigue siendo hecho y suma") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const auto [valve, pump] = regar_hasta_30s(m);
  const auto now = at(10, 0);
  m.tick(now, 121000);
  m.room().on_device_state(pump, false, now, 121500);
  m.tick(now, 122600);
  m.room().on_device_state(valve, false, now, 123000);
  m.tick(now, 123100);
  const auto st = estado(m, 123100);
  const auto run = st["irrigation"]["today"][0];
  CHECK(run["completed"].as<bool>());
  CHECK(!run["uncertain"].as<bool>());
  CHECK_NEAR(run["effective_s"].as<double>(), 120.0, 1.5);
  CHECK_NEAR(st["irrigation"]["today_zones"][0]["s"].as<double>(), 120.0, 1.5);
}

// La bomba confirma el apagado pero la válvula nunca confirma el cierre: el control sigue esperando y, pasado el plazo,
// la corrida es incierta aunque el reloj la dé por cumplida.
TEST_CASE("riego: cerrando sin ver la válvula cerrada más allá del plazo, lo regado es incierto") {
  const IrrigationConfig config = cptest::irrigation_room().irrigation;
  Irrigation irrigation(config);
  Arbiter arbiter;
  std::map<std::string, bool> observed{{"riego1/zona1", true}, {"riego1/bomba", true}};
  std::map<std::string, uint32_t> observed_at{{"riego1/zona1", 1000}, {"riego1/bomba", 1000}};
  CHECK(irrigation.request(1, 60 * 1000, Owner::MANUAL, "manual"));
  irrigation.tick(0, arbiter, &observed, &observed_at);
  irrigation.tick(1000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pumping"));
  irrigation.tick(61000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pump_stopped"));
  observed["riego1/bomba"] = false;
  observed_at["riego1/bomba"] = 62000;
  irrigation.tick(63000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("valve_closed"));
  CHECK_EQ(irrigation.runs().size(), 1U);
  if (irrigation.runs().size() != 1U) return;
  CHECK(!irrigation.run_uncertain(irrigation.runs()[0], 64000));
  const uint32_t late = 63000 + config.confirm_timeout_ms + 1000;
  irrigation.tick(late, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("valve_closed"));
  CHECK(irrigation.runs()[0].completed);
  CHECK(!irrigation.runs()[0].end_confirmed);
  CHECK(irrigation.run_uncertain(irrigation.runs()[0], late));
}

// El nodo reaparece reportando 0 s con 120 s pedidos: aviso riego-limite:riego1 al ver el 0; al reaparecer (volcado + ping)
// sale el set de 120 s; al reportar 120 el aviso se cierra. Lo pedido sobrevive al reinicio del master (devices guarda zone_max_s).
TEST_CASE("riego: el nodo reaparece con el máximo en 0: aviso, reenvío del pedido y persistencia") {
  MemoryStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const auto now = at(10, 0);
  const auto numero = [&](const char *name, int value, uint32_t ms, uint32_t connection = 0) {
    m.on_esphome_event("riego1", {"state", std::string("{\"id\":\"number/") + name + "\",\"value\":" + std::to_string(value) +
        ",\"min_value\":\"0\",\"max_value\":\"604800\"}", ""}, now, ms, connection);
  };
  numero("Zona min abierta", 30, 1000);
  numero("Zona max abierta", 180, 1000);
  CHECK_EQ(m.api("POST", "/cp/api/devices/setting", "", R"({"device":"riego1","entity":"number/Zona max abierta","value":120})", now, 2000).status, 200);
  numero("Zona max abierta", 120, 3000);
  const std::string aviso = "riego-limite:riego1";
  CHECK_EQ(m.room().alerts().active().count(aviso), 0U);
  m.take_outbox();
  // El nodo pierde el límite y reaparece: volcado en otra conexión y ping.
  numero("Zona max abierta", 0, 6000, 7);
  CHECK_EQ(m.room().alerts().active().count(aviso), 1U);
  m.on_esphome_event("riego1", {"ping", "", ""}, now, 9000, 7);
  size_t reenvios = 0;
  for (const auto &r : m.take_outbox())
    if (r.path.find("Zona%20max%20abierta/set?value=120") != std::string::npos) ++reenvios;
  CHECK_EQ(reenvios, 1U);
  const auto activo = m.room().alerts().active().find(aviso);
  if (activo != m.room().alerts().active().end()) CHECK(activo->second.text.find("El riego perdió su límite") == 0);
  // El nodo aplica el reenvío: el aviso se cierra.
  numero("Zona max abierta", 120, 10000, 7);
  CHECK_EQ(m.room().alerts().active().count(aviso), 0U);
  const auto devices = parse_json(m.api("GET", "/cp/api/devices", "", "", now, 11000).body);
  CHECK_NEAR(devices["devices"][0]["zone_max_configured_s"].as<double>(), 120.0, .01);
  Master reiniciado(&store, nullptr, nullptr);
  reiniciado.begin();
  const auto after = parse_json(reiniciado.api("GET", "/cp/api/devices", "", "", now, 1000).body);
  CHECK_NEAR(after["devices"][0]["zone_max_configured_s"].as<double>(), 120.0, .01);
}

// Un nodo que nunca recibió un máximo del master (nada pedido) reportando 0 no dispara el aviso.
TEST_CASE("riego: sin máximo pedido no hay aviso de límite perdido") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const auto now = at(10, 0);
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona min abierta","value":30,"min_value":"0","max_value":"604800"})", ""}, now, 1000);
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":180,"min_value":"0","max_value":"604800"})", ""}, now, 1000);
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":0,"min_value":"0","max_value":"604800"})", ""}, now, 2000);
  CHECK_EQ(m.room().alerts().active().count("riego-limite:riego1"), 0U);
}
