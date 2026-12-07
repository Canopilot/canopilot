// Alta con sonda (devices/probe): la dirección se prueba con el protocolo elegido y sólo un equipo que contesta queda
// en el registro. La sonda no se lista, no se guarda, no toca los nombres dados de baja y vence sola.
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

struct Banco {
  MemStore store;
  Master m{&store, nullptr, nullptr};
  uint32_t ms{1000};
  Banco() { m.begin(); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, at(10, 0), ms);
  }
  JsonDocument devices() {
    JsonDocument doc;
    deserializeJson(doc, m.api("GET", "/cp/api/devices", "", "", at(10, 0), ms).body);
    return doc;
  }
  std::string estado_sonda(const std::string &host, uint16_t port) {
    JsonDocument doc = devices();
    std::string estado;
    for (JsonObjectConst p : doc["probes"].as<JsonArrayConst>())
      if (p["host"] == host && p["port"] == port) estado = p["state"].as<std::string>();
    return estado;
  }
  size_t listados() { return devices()["devices"].size(); }
  // Un tick y la respuesta al sondeo del equipo, si salió.
  bool contestar_sondeo(const std::string &id, int status, const std::string &body) {
    m.tick(at(10, 0), ms);
    bool salio = false;
    for (const auto &q : m.take_outbox()) {
      if (q.device != id || q.purpose != HttpRequest::Purpose::POLL) continue;
      m.on_response(q, status, body, at(10, 0), ms);
      salio = true;
    }
    m.tick(at(10, 0), ms);
    return salio;
  }
  // Un tick y la respuesta a GET /cp/node de la sonda ESPHome, si salió.
  bool contestar_nodo(const std::string &id, int status, const std::string &body) {
    m.tick(at(10, 0), ms);
    bool salio = false;
    for (const auto &q : m.take_outbox()) {
      if (q.device != id || q.purpose != HttpRequest::Purpose::PROBE) continue;
      m.on_response(q, status, body, at(10, 0), ms);
      salio = true;
    }
    m.tick(at(10, 0), ms);
    return salio;
  }
  void estado_esphome(const std::string &id, const std::string &json) {
    m.on_esphome_event(id, SseEvent{"state", json, ""}, at(10, 0), ms);
    m.tick(at(10, 0), ms);
  }
  std::string id_sonda(const std::string &host, uint16_t port) {
    JsonDocument doc = devices();
    std::string id;
    for (JsonObjectConst p : doc["probes"].as<JsonArrayConst>())
      if (p["host"] == host && p["port"] == port) id = p["id"].as<std::string>();
    return id;
  }
};

}  // namespace

TEST_CASE("alta con sonda: un Shelly que contesta pasa a nuevo; uno que no habla Shelly o no contesta no queda") {
  Banco b;
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.40","port":80,"id":"enchufe1"})").status, 200);
  CHECK(b.m.registry().find("enchufe1") != nullptr);
  CHECK_EQ(b.listados(), 0u);  // la sonda no se lista
  CHECK_EQ(b.estado_sonda("192.168.1.40", 80), std::string("probing"));
  CHECK(b.store.data["devices"].find("enchufe1") == std::string::npos);  // ni se guarda
  CHECK(b.contestar_sondeo("enchufe1", 200, R"({"sys":{"mac":"AA"},"switch:0":{"id":0,"output":false}})"));
  CHECK_EQ(b.estado_sonda("192.168.1.40", 80), std::string("ok"));
  CHECK_EQ(b.listados(), 1u);
  CHECK(b.store.data["devices"].find("enchufe1") != std::string::npos);

  // Un 200 que no es Shelly (la página de otro servidor): no es contacto.
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.41","port":80,"id":"otro"})").status, 200);
  CHECK(b.contestar_sondeo("otro", 200, "<html>hola</html>"));
  CHECK_EQ(b.estado_sonda("192.168.1.41", 80), std::string("other"));
  CHECK(b.m.registry().find("otro") == nullptr);

  // Sin conexión: no_response, y nada en el registro.
  CHECK_EQ(b.post("devices/probe", R"({"driver":"tasmota","host":"192.168.1.42","port":80,"id":"mudo"})").status, 200);
  CHECK(b.contestar_sondeo("mudo", -1, ""));
  CHECK_EQ(b.estado_sonda("192.168.1.42", 80), std::string("no_response"));
  CHECK(b.m.registry().find("mudo") == nullptr);
  CHECK_EQ(b.listados(), 1u);
}

TEST_CASE("alta con sonda: doble clic abre una sola sonda; vence sola y su respuesta tardía se descarta") {
  Banco b;
  const char *cuerpo = R"({"driver":"esphome","host":"192.168.1.50","port":80,"id":"clima1"})";
  CHECK_EQ(b.post("devices/probe", cuerpo).status, 200);
  CHECK_EQ(b.post("devices/probe", cuerpo).status, 200);
  CHECK_EQ(b.m.registry().devices().size(), 1u);
  // Un alta sin contacto en la misma dirección choca con la sonda en curso.
  CHECK_EQ(b.post("devices/add", cuerpo).status, 400);
  b.m.tick(at(10, 0), b.ms);
  HttpRequest viejo;
  for (const auto &q : b.m.take_outbox()) if (q.device == "clima1") viejo = q;  // /cp/node del ESPHome
  b.ms += 13000;  // pasa la ventana de la sonda sin un evento del nodo
  b.m.tick(at(10, 0), b.ms);
  CHECK(b.m.registry().find("clima1") == nullptr);
  CHECK_EQ(b.estado_sonda("192.168.1.50", 80), std::string("no_response"));
  if (!viejo.device.empty()) b.m.on_response(viejo, 200, R"({"mode":"normal"})", at(10, 0), b.ms);
  b.m.on_esphome_event("clima1", SseEvent{"ping", "{}", ""}, at(10, 0), b.ms);
  b.m.tick(at(10, 0), b.ms);
  CHECK(b.m.registry().find("clima1") == nullptr);
  CHECK_EQ(b.listados(), 0u);
}

TEST_CASE("alta con sonda: un ESPHome que manda un evento pasa a nuevo; la sonda no toca los nombres dados de baja") {
  Banco b;
  b.m.registry().decommission("clima1");
  CHECK_EQ(b.post("devices/probe", R"({"driver":"esphome","host":"192.168.1.51","port":6053,"id":"clima1"})").status, 200);
  b.ms += 13000;
  b.m.tick(at(10, 0), b.ms);
  CHECK(b.m.registry().decommissioned_names().count("clima1") == 1);  // la sonda vencida no lo sacó de la lista
  CHECK_EQ(b.post("devices/probe", R"({"driver":"esphome","host":"192.168.1.51","port":6053,"id":"clima1"})").status, 200);
  b.m.on_esphome_event("clima1", SseEvent{"state", R"({"id":"sensor/Temperatura","name":"Temperatura","state":"24.0 °C","value":24})", ""},
                       at(10, 0), b.ms);
  b.m.tick(at(10, 0), b.ms);
  const Device *d = b.m.registry().find("clima1");
  CHECK(d != nullptr && !d->probe && d->status == DeviceStatus::NEW);
  CHECK_EQ(b.estado_sonda("192.168.1.51", 6053), std::string("ok"));
  CHECK(b.m.registry().decommissioned_names().count("clima1") == 0);  // como el alta a mano, recién con el equipo que contestó
}

TEST_CASE("alta con sonda: GET devices informa el estado de mDNS que da el host") {
  Banco b;
  auto estado = [&]() { return b.devices()["mdns"]["state"].as<std::string>(); };
  CHECK_EQ(estado(), std::string("unknown"));
  b.m.on_mdns_report(Master::MdnsReport::SEARCHING, b.ms);
  CHECK_EQ(estado(), std::string("searching"));
  b.m.on_mdns_report(Master::MdnsReport::PASS, b.ms);
  b.ms += 5000;
  CHECK_EQ(estado(), std::string("done"));
  CHECK_EQ(b.devices()["mdns"]["age_s"].as<int>(), 5);
  b.m.on_mdns_report(Master::MdnsReport::OFF, b.ms);
  CHECK_EQ(estado(), std::string("off"));
}

// LIVIANOS 7: un alta por IP sin nombre escrito entra con el nombre de su tipo, que dice GET /cp/node.
TEST_CASE("alta con sonda sin nombre: entra con el nombre de su tipo, numerado; un nombre escrito no se pisa") {
  Banco b;
  CHECK_EQ(b.post("devices/add", R"({"driver":"esphome","host":"192.168.1.60","port":80,"id":"potencia1","label":"Potencia 1"})").status, 200);
  CHECK_EQ(b.post("devices/probe",
                  R"({"driver":"esphome","host":"192.168.1.61","port":80,"id":"equipo1","label":"Equipo 1","auto_name":true})").status, 200);
  // El evento del stream llega antes que /cp/node: sin el tipo, la sonda espera.
  b.estado_esphome("equipo1", R"({"id":"switch/Salida 1","name":"Salida 1","state":"OFF","value":false})");
  CHECK(b.m.registry().find("equipo1") != nullptr);
  CHECK(b.m.registry().find("equipo1")->probe);
  CHECK(b.contestar_nodo("equipo1", 200, R"({"mode":"normal","outputs":8,"project":"canopilot.potencia"})"));
  const Device *d = b.m.registry().find("potencia2");
  CHECK(d != nullptr);
  if (d != nullptr) CHECK_EQ(d->label, std::string("Potencia 2"));
  CHECK(b.m.registry().find("equipo1") == nullptr);
  CHECK_EQ(b.id_sonda("192.168.1.61", 80), std::string("potencia2"));  // la web sigue al equipo por este id
  CHECK(b.store.data["devices"].find("potencia2") != std::string::npos);

  // Con nombre escrito (sin auto_name), el proyecto no lo cambia.
  CHECK_EQ(b.post("devices/probe",
                  R"({"driver":"esphome","host":"192.168.1.62","port":80,"id":"bomba-patio","label":"Bomba del patio"})").status, 200);
  CHECK(b.contestar_nodo("bomba-patio", 200, R"({"mode":"normal","outputs":4,"project":"canopilot.riego"})"));
  const Device *escrito = b.m.registry().find("bomba-patio");
  CHECK(escrito != nullptr);
  if (escrito != nullptr) CHECK(!escrito->probe && escrito->label == "Bomba del patio");
  CHECK(b.m.registry().find("riego1") == nullptr);
}

TEST_CASE("alta con sonda sin nombre: un firmware viejo, sin «project» en /cp/node, sigue entrando (Clima por sus señales, si no «Equipo N»)") {
  Banco b;
  CHECK_EQ(b.post("devices/probe",
                  R"({"driver":"esphome","host":"192.168.1.70","port":80,"id":"equipo1","label":"Equipo 1","auto_name":true})").status, 200);
  CHECK(b.contestar_nodo("equipo1", 200, R"({"mode":"normal","outputs":0})"));
  CHECK(b.m.registry().find("equipo1") != nullptr);
  CHECK(b.m.registry().find("equipo1")->probe);  // sin proyecto, espera una señal para saber el tipo
  // Una señal del catálogo de Clima (Nodos/Clima publica «Temperatura clima_<chip>»).
  b.estado_esphome("equipo1",
                   R"({"id":"sensor/Temperatura clima_sht3x_44","name":"Temperatura clima_sht3x_44","state":"24.0 °C","value":24,"uom":"°C"})");
  const Device *clima = b.m.registry().find("clima1");
  CHECK(clima != nullptr);
  if (clima != nullptr) CHECK(!clima->probe && clima->label == "Clima 1");
  CHECK_EQ(b.estado_sonda("192.168.1.70", 80), std::string("ok"));

  // Otro firmware viejo sin señales de Clima: queda el nombre del alta.
  CHECK_EQ(b.post("devices/probe",
                  R"({"driver":"esphome","host":"192.168.1.71","port":80,"id":"equipo2","label":"Equipo 2","auto_name":true})").status, 200);
  CHECK(b.contestar_nodo("equipo2", 200, R"({"mode":"normal","outputs":8})"));
  b.estado_esphome("equipo2", R"({"id":"switch/Salida 1","name":"Salida 1","state":"OFF","value":false})");
  const Device *viejo = b.m.registry().find("equipo2");
  CHECK(viejo != nullptr);
  if (viejo != nullptr) CHECK(!viejo->probe && viejo->label == "Equipo 2");
  CHECK(b.m.registry().find("potencia1") == nullptr);
}
