// «Corregir dirección» es una sonda con replace. Si la dirección nueva contesta, el mismo equipo se muda de
// una vez, con su ID y sus enlaces; si no contesta o contesta un nodo de otro tipo, no se toca nada. Tras mudar, restaurar
// o reemplazar queda una revisión pendiente en el master (GET views «revision») hasta que alguien la cierra.
// La sonda ignora replace y pasa a equipo nuevo en la dirección nueva (el viejo sigue en la
// suya), GET views no trae «revision» y POST views con revision no la guarda.
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool fallar{false};
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    if (fallar) return false;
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
  JsonDocument get(const std::string &path) {
    JsonDocument doc;
    deserializeJson(doc, m.api("GET", "/cp/api/" + path, "", "", at(10, 0), ms).body);
    return doc;
  }
  JsonObjectConst sonda(JsonDocument &doc, const std::string &host) {
    JsonObjectConst found;
    for (JsonObjectConst p : doc["probes"].as<JsonArrayConst>())
      if (p["host"] == host) found = p;
    return found;
  }
  // Un tick y la respuesta a los pedidos de ese id con ese propósito.
  void contestar(const std::string &id, HttpRequest::Purpose purpose, int status, const std::string &body) {
    m.tick(at(10, 0), ms);
    for (const auto &q : m.take_outbox())
      if (q.device == id && q.purpose == purpose) m.on_response(q, status, body, at(10, 0), ms);
    m.tick(at(10, 0), ms);
  }
  std::string id_sonda(const std::string &host) {
    JsonDocument doc = get("devices");
    return sonda(doc, host)["id"] | "";
  }
  void enchufe() {
    CHECK_EQ(post("devices/add", R"({"id":"enchufe1","driver":"shelly","host":"192.168.1.40"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"enchufe1","links":[{"entity":"switch:0","key":"enchufe1/out","role":"extractor"}]})").status, 200);
  }
};

}  // namespace

TEST_CASE("corregir dirección: la sonda con replace muda el mismo equipo, con su ID y enlaces, sólo cuando contesta") {
  Banco b;
  b.enchufe();
  const uint32_t revision = b.m.registry().find("enchufe1")->endpoint_revision;
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.45","port":80,"replace":"enchufe1"})").status, 200);
  const std::string sonda = b.id_sonda("192.168.1.45");
  CHECK(!sonda.empty());
  CHECK(sonda != "enchufe1");
  // Mientras prueba, el equipo sigue en su dirección.
  CHECK_EQ(b.m.registry().find("enchufe1")->host, std::string("192.168.1.40"));
  b.contestar(sonda, HttpRequest::Purpose::POLL, 200, R"({"sys":{"mac":"AA"},"switch:0":{"id":0,"output":false}})");
  const Device *d = b.m.registry().find("enchufe1");
  CHECK(d != nullptr);
  CHECK_EQ(d->host, std::string("192.168.1.45"));
  CHECK_EQ(d->endpoint_revision, revision + 1);
  CHECK(d->status == DeviceStatus::CONFIRMED);
  CHECK_EQ(d->links.size(), 1u);
  CHECK_EQ(d->links[0].key, std::string("enchufe1/out"));
  CHECK(b.m.registry().find(sonda) == nullptr);
  CHECK_EQ(b.get("devices")["devices"].size(), 1u);  // ni un equipo nuevo ni el viejo duplicado
  CHECK(b.store.data["devices"].find("192.168.1.45") != std::string::npos);
  JsonDocument doc = b.get("devices");
  CHECK_EQ(b.sonda(doc, "192.168.1.45")["state"].as<std::string>(), std::string("ok"));
  CHECK_EQ(b.sonda(doc, "192.168.1.45")["id"].as<std::string>(), std::string("enchufe1"));
  CHECK_EQ(b.sonda(doc, "192.168.1.45")["replace"].as<std::string>(), std::string("enchufe1"));
  JsonDocument views = b.get("views");
  CHECK_EQ(views["revision"]["kind"].as<std::string>(), std::string("move"));
  CHECK_EQ(views["revision"]["device"].as<std::string>(), std::string("enchufe1"));
}

TEST_CASE("corregir dirección: sin respuesta, con otro protocolo o con un guardado fallido, el equipo queda donde estaba") {
  Banco b;
  b.enchufe();
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.46","port":80,"replace":"enchufe1"})").status, 200);
  b.contestar(b.id_sonda("192.168.1.46"), HttpRequest::Purpose::POLL, -1, "");
  CHECK_EQ(b.m.registry().find("enchufe1")->host, std::string("192.168.1.40"));
  JsonDocument doc = b.get("devices");
  CHECK_EQ(b.sonda(doc, "192.168.1.46")["state"].as<std::string>(), std::string("no_response"));

  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.47","port":80,"replace":"enchufe1"})").status, 200);
  b.contestar(b.id_sonda("192.168.1.47"), HttpRequest::Purpose::POLL, 200, "<html>router</html>");
  doc = b.get("devices");
  CHECK_EQ(b.sonda(doc, "192.168.1.47")["state"].as<std::string>(), std::string("other"));
  CHECK_EQ(b.m.registry().find("enchufe1")->host, std::string("192.168.1.40"));

  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.48","port":80,"replace":"enchufe1"})").status, 200);
  const std::string sonda = b.id_sonda("192.168.1.48");
  b.store.fallar = true;
  b.contestar(sonda, HttpRequest::Purpose::POLL, 200, R"({"sys":{"mac":"AA"},"switch:0":{"id":0,"output":false}})");
  b.store.fallar = false;
  doc = b.get("devices");
  CHECK_EQ(b.sonda(doc, "192.168.1.48")["state"].as<std::string>(), std::string("error"));
  CHECK_EQ(b.m.registry().find("enchufe1")->host, std::string("192.168.1.40"));
  CHECK(b.m.registry().find(sonda) == nullptr);
  CHECK(b.get("views")["revision"].isNull());
}

TEST_CASE("corregir dirección: un nodo de otro tipo no es la misma unidad y no se muda") {
  Banco b;
  CHECK_EQ(b.post("devices/add", R"({"id":"potencia1","driver":"esphome","host":"192.168.1.60"})").status, 200);
  b.m.registry().find("potencia1")->fw_known_project = "canopilot.potencia";
  CHECK_EQ(b.post("devices/probe", R"({"driver":"esphome","host":"192.168.1.61","port":80,"replace":"potencia1"})").status, 200);
  const std::string sonda = b.id_sonda("192.168.1.61");
  b.m.on_esphome_event(sonda, SseEvent{"ping", "{}", ""}, at(10, 0), b.ms);
  b.contestar(sonda, HttpRequest::Purpose::PROBE, 200, R"({"mode":"normal","project":"canopilot.riego"})");
  JsonDocument doc = b.get("devices");
  CHECK_EQ(b.sonda(doc, "192.168.1.61")["state"].as<std::string>(), std::string("different"));
  CHECK_EQ(b.m.registry().find("potencia1")->host, std::string("192.168.1.60"));
  CHECK(b.m.registry().find(sonda) == nullptr);
  // El mismo tipo sí se muda.
  CHECK_EQ(b.post("devices/probe", R"({"driver":"esphome","host":"192.168.1.62","port":80,"replace":"potencia1"})").status, 200);
  const std::string otra = b.id_sonda("192.168.1.62");
  b.m.on_esphome_event(otra, SseEvent{"ping", "{}", ""}, at(10, 0), b.ms);
  b.contestar(otra, HttpRequest::Purpose::PROBE, 200, R"({"mode":"normal","project":"canopilot.potencia"})");
  CHECK_EQ(b.m.registry().find("potencia1")->host, std::string("192.168.1.62"));
}

TEST_CASE("corregir dirección: replace exige el equipo, su tipo y una sola dirección en prueba") {
  Banco b;
  b.enchufe();
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.45","replace":"nadie"})").status, 404);
  CHECK_EQ(b.post("devices/probe", R"({"driver":"tasmota","host":"192.168.1.45","replace":"enchufe1"})").status, 400);
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.45","replace":3})").status, 400);
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.45","replace":"enchufe1"})").status, 200);
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.45","replace":"enchufe1"})").status, 200);  // doble clic
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.49","replace":"enchufe1"})").status, 409);
  // Un nuevo sin enlaces agregado con otro tipo sí se corrige con el tipo que contesta.
  CHECK_EQ(b.post("devices/add", R"({"id":"mal","driver":"esphome","host":"192.168.1.80"})").status, 200);
  CHECK_EQ(b.post("devices/probe", R"({"driver":"shelly","host":"192.168.1.81","replace":"mal"})").status, 200);
  b.contestar(b.id_sonda("192.168.1.81"), HttpRequest::Purpose::POLL, 200, R"({"sys":{"mac":"AA"},"switch:0":{"id":0,"output":false}})");
  const Device *mal = b.m.registry().find("mal");
  CHECK(mal != nullptr && mal->driver == DriverKind::SHELLY && mal->host == "192.168.1.81");
}

TEST_CASE("revisión pendiente: restaurar y reemplazar la dejan en el master para todos; sólo se cierra con null") {
  Banco b;
  b.enchufe();
  const std::string respaldo = b.m.api("GET", "/cp/api/backup", "", "", at(10, 0), b.ms).body;
  CHECK_EQ(b.post("backup", respaldo).status, 200);
  CHECK_EQ(b.get("views")["revision"]["kind"].as<std::string>(), std::string("restore"));
  // Otro arranque (otro navegador, otro día) la sigue viendo.
  Master reinicio(&b.store, nullptr, nullptr);
  reinicio.begin();
  JsonDocument views;
  deserializeJson(views, reinicio.api("GET", "/cp/api/views", "", "", at(10, 0), b.ms).body);
  CHECK_EQ(views["revision"]["kind"].as<std::string>(), std::string("restore"));
  // La pantalla se guarda sin pisarla; la web no la escribe, sólo la cierra.
  CHECK_EQ(b.post("views", R"({"pantalla":{"monitorear":true}})").status, 200);
  CHECK_EQ(b.get("views")["revision"]["kind"].as<std::string>(), std::string("restore"));
  CHECK_EQ(b.post("views", R"({"revision":{"kind":"move"}})").status, 400);
  CHECK_EQ(b.post("views", R"({"revision":null})").status, 200);
  CHECK(b.get("views")["revision"].isNull());
  CHECK(b.get("views")["pantalla"]["monitorear"].as<bool>());
  CHECK(b.store.data["views"].find("revision") == std::string::npos);

  // Un equipo nuevo donde había uno quitado es un reemplazo: al guardarlo, revisión.
  CHECK_EQ(b.post("devices/remove", R"({"id":"enchufe1"})").status, 200);
  CHECK_EQ(b.post("devices/add", R"({"id":"enchufe2","driver":"shelly","host":"192.168.1.40"})").status, 200);
  CHECK_EQ(b.post("devices/confirm", R"({"id":"enchufe2","links":[{"entity":"switch:0","key":"enchufe2/out","role":"extractor"}]})").status, 200);
  CHECK_EQ(b.get("views")["revision"]["kind"].as<std::string>(), std::string("replace"));
  CHECK_EQ(b.get("views")["revision"]["device"].as<std::string>(), std::string("enchufe2"));
  // Uno sin antecesor no deja revisión.
  CHECK_EQ(b.post("views", R"({"revision":null})").status, 200);
  CHECK_EQ(b.post("devices/add", R"({"id":"enchufe3","driver":"shelly","host":"192.168.1.70"})").status, 200);
  CHECK_EQ(b.post("devices/confirm", R"({"id":"enchufe3","links":[]})").status, 200);
  CHECK(b.get("views")["revision"].isNull());
}
