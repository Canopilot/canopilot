// Alta de salidas: la función se pide sólo cuando el rol nuevo vuelve operativo un programa o un ambiente.
// Descubrir y reconocer no mandan órdenes. Confirmar de nuevo conserva credenciales y protecciones.
#include <algorithm>
#include <map>
#include <string>
#include <vector>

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

struct Sala {
  MemStore store;
  Master m{&store, nullptr, nullptr};
  uint32_t ms{1000};
  Sala() { m.begin(); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, at(10, 0), ms);
  }
  void descubrir(DriverKind driver, const char *host, const char *name) {
    m.on_discovered(driver, host, name, false, ms);
  }
};

const char *kProgramaZona2 =
    R"({"zones":[{"zone":2,"enabled":true,"unit":"s","flow_ml_min":0,)"
    R"("blocks":[{"count":1,"amount":60,"start_min":480,"every_min":60}]}]})";

std::string ambiente(const char *nombre, bool enabled) {
  return std::string(R"({"controllers":[{"id":"hr","name":")") + nombre +
         R"(","variable":"rh","source":{"op":"single","points":["sht-a"]},)"
         R"("targets":[{"phase":"vege","day":60,"night":60}],"band":5,)"
         R"("outputs":[{"role":"extractor","direction":"lowers"}],"enabled":)" +
         (enabled ? "true" : "false") + "}]}";
}

std::string confirmar(const char *id, const char *entity, const char *key, const char *role, const char *funcion,
                      const char *kind = "potencia") {
  std::string body = std::string(R"({"id":")") + id + R"(","kind":")" + kind + R"(","links":[{"entity":")" + entity +
                     R"(","key":")" + key + R"(","role":")" + role + "\"";
  if (funcion != nullptr) body += std::string(R"(,"funcion":")") + funcion + "\"";
  body += "}]}";
  return body;
}

bool tiene_rol(const Device *d, const char *role) {
  if (d == nullptr) return false;
  for (const auto &l : d->links)
    if (l.role == role) return true;
  return false;
}

bool vio(const Device *d, const std::string &entity) {
  return d != nullptr && std::find(d->seen_entities.begin(), d->seen_entities.end(), entity) != d->seen_entities.end();
}

size_t ordenes(const std::vector<HttpRequest> &out) {
  size_t n = 0;
  for (const auto &r : out)
    if (r.purpose == HttpRequest::Purpose::COMMAND) n++;
  return n;
}

}  // namespace

TEST_CASE("alta salidas: un programa activo sin salida pide la función y no manda órdenes") {
  Sala s;
  s.descubrir(DriverKind::SHELLY, "192.168.1.40", "rele-riego");
  CHECK_EQ(s.post("irrigation/programs", kProgramaZona2).status, 200);
  s.m.take_outbox();
  const ApiResponse malo = s.post("devices/confirm", confirmar("rele-riego", "switch:0", "rele-riego/zona2", "zona2", nullptr, "riego"));
  CHECK_EQ(malo.status, 400);
  CHECK(malo.body.find("funci") != std::string::npos);
  CHECK(malo.body.find("zona 2") != std::string::npos);
  const Device *d = s.m.registry().find("rele-riego");
  CHECK(d != nullptr && d->status == DeviceStatus::NEW);
  CHECK(!tiene_rol(d, "zona2"));
  CHECK_EQ(ordenes(s.m.take_outbox()), 0U);

  const ApiResponse bien =
      s.post("devices/confirm", confirmar("rele-riego", "switch:0", "rele-riego/zona2", "zona2", "zona2", "riego"));
  CHECK_EQ(bien.status, 200);
  CHECK(tiene_rol(s.m.registry().find("rele-riego"), "zona2"));
  CHECK_EQ(ordenes(s.m.take_outbox()), 0U);
}

TEST_CASE("alta salidas: un ambiente activo sin salida pide la función; apagado o ya operativo no") {
  Sala s;
  CHECK(s.m.registry().add_manual(DriverKind::ESPHOME, "127.0.0.1", "sht-a"));
  CHECK(s.m.registry().confirm("sht-a", "sht-a", "cuarto", "clima", {{"sensor/Humedad", "sht-a/rh", ""}}));
  CHECK_EQ(s.post("controllers", ambiente("Humedad", true)).status, 200);
  s.descubrir(DriverKind::SHELLY, "192.168.1.41", "rele-humedad");
  s.m.take_outbox();
  const ApiResponse malo =
      s.post("devices/confirm", confirmar("rele-humedad", "switch:0", "rele-humedad/extractor", "extractor", nullptr));
  CHECK_EQ(malo.status, 400);
  CHECK(malo.body.find("funci") != std::string::npos);
  CHECK(malo.body.find("Humedad") != std::string::npos);
  CHECK(s.m.registry().find("rele-humedad")->status == DeviceStatus::NEW);

  CHECK_EQ(s.post("devices/confirm", confirmar("rele-humedad", "switch:0", "rele-humedad/extractor", "extractor", "extractor"))
               .status,
           200);
  CHECK(tiene_rol(s.m.registry().find("rele-humedad"), "extractor"));
  CHECK_EQ(ordenes(s.m.take_outbox()), 0U);

  // El mismo rol ya dejó el ambiente operativo: repetir el alta no vuelve a pedir la función.
  CHECK_EQ(s.post("devices/confirm", confirmar("rele-humedad", "switch:0", "rele-humedad/extractor", "extractor", nullptr))
               .status,
           200);

  s.descubrir(DriverKind::SHELLY, "192.168.1.42", "rele-extra");
  CHECK_EQ(s.post("devices/confirm", confirmar("rele-extra", "switch:0", "rele-extra/extractor", "extractor", nullptr)).status,
           200);

  // Una función que no es el rol se rechaza aunque el ambiente ya esté operativo.
  s.descubrir(DriverKind::SHELLY, "192.168.1.43", "rele-mal");
  const ApiResponse distinta =
      s.post("devices/confirm", confirmar("rele-mal", "switch:0", "rele-mal/extractor", "extractor", "luz"));
  CHECK_EQ(distinta.status, 400);
  CHECK(distinta.body.find("coincidir con el rol") != std::string::npos);
  CHECK(s.m.registry().find("rele-mal")->status == DeviceStatus::NEW);
}

TEST_CASE("alta salidas: un programa o un ambiente apagado no pide función") {
  Sala s;
  CHECK(s.m.registry().add_manual(DriverKind::ESPHOME, "127.0.0.1", "sht-a"));
  CHECK(s.m.registry().confirm("sht-a", "sht-a", "cuarto", "clima", {{"sensor/Humedad", "sht-a/rh", ""}}));
  CHECK_EQ(s.post("controllers", ambiente("Humedad", false)).status, 200);
  CHECK_EQ(s.post("irrigation/programs",
                  R"({"zones":[{"zone":3,"enabled":false,"unit":"s","flow_ml_min":0,)"
                  R"("blocks":[{"count":1,"amount":60,"start_min":480,"every_min":60}]}]})")
               .status,
           200);
  s.descubrir(DriverKind::SHELLY, "192.168.1.44", "rele-apagado");
  CHECK_EQ(s.post("devices/confirm", confirmar("rele-apagado", "switch:0", "rele-apagado/zona3", "zona3", nullptr, "riego")).status,
           200);
  s.descubrir(DriverKind::SHELLY, "192.168.1.45", "rele-ambiente-off");
  CHECK_EQ(s.post("devices/confirm",
                  confirmar("rele-ambiente-off", "switch:0", "rele-ambiente-off/extractor", "extractor", nullptr))
               .status,
           200);
}

TEST_CASE("alta salidas: CO2 sin sensor se rechaza aunque venga la función y no abre la válvula") {
  Sala s;
  s.descubrir(DriverKind::ESPHOME, "192.168.1.46", "valvula-co2");
  s.m.take_outbox();
  s.m.on_esphome_event("valvula-co2", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, at(10, 0), s.ms);
  const ApiResponse r = s.post(
      "devices/confirm", confirmar("valvula-co2", "switch/Valvula CO2", "valvula-co2/valvula", "co2_valvula", "co2_valvula"));
  CHECK_EQ(r.status, 400);
  CHECK(r.body.find("sensor") != std::string::npos);
  CHECK(r.body.find("funci") == std::string::npos);
  const Device *d = s.m.registry().find("valvula-co2");
  CHECK(d != nullptr && d->status == DeviceStatus::NEW);
  for (const auto &q : s.m.take_outbox()) {
    CHECK(q.purpose != HttpRequest::Purpose::COMMAND);
    CHECK(q.path.find("turn_on") == std::string::npos);
  }
}

TEST_CASE("alta salidas: repetir el alta conserva credenciales, dimmable y apagar_sin_dueno y no manda otra orden") {
  Sala s;
  s.descubrir(DriverKind::ESPHOME, "192.168.1.47", "pot1");
  s.m.take_outbox();
  const char *primero =
      R"({"id":"pot1","kind":"potencia","user":"admin","password":"secreta","links":[{"entity":"switch/Salida 1","key":"pot1/salida1","role":"deshumidificador","dimmable":false,"apagar_sin_dueno":false}]})";
  CHECK_EQ(s.post("devices/confirm", primero).status, 200);
  s.m.take_outbox();
  const char *repetido =
      R"({"id":"pot1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"pot1/salida1","role":"deshumidificador"}]})";
  CHECK_EQ(s.post("devices/confirm", repetido).status, 200);
  const Device *d = s.m.registry().find("pot1");
  CHECK(d != nullptr);
  CHECK_EQ(d->user, std::string("admin"));
  CHECK_EQ(d->password, std::string("secreta"));
  CHECK(!d->links.empty());
  CHECK(d->links[0].dimmable == false);
  CHECK(d->links[0].apagar_sin_dueno == false);
  CHECK(tiene_rol(d, "deshumidificador"));
  for (const auto &q : s.m.take_outbox()) CHECK(q.purpose != HttpRequest::Purpose::COMMAND);
}

TEST_CASE("alta salidas: descubrir o reconocer un relé genérico no emite órdenes ni le asigna rol") {
  Sala s;
  s.descubrir(DriverKind::SHELLY, "192.168.1.48", "shelly1");
  s.descubrir(DriverKind::TASMOTA, "192.168.1.49", "tasmota1");
  s.descubrir(DriverKind::ESPHOME, "192.168.1.50", "esphome1");
  s.m.tick(at(10, 0), s.ms);
  for (const auto &q : s.m.take_outbox()) {
    CHECK(q.purpose != HttpRequest::Purpose::COMMAND);
    CHECK(!q.energizes);
    if (q.device == "shelly1" && q.purpose == HttpRequest::Purpose::POLL)
      s.m.on_response(q, 200, R"({"switch:0":{"output":true}})", at(10, 0), s.ms);
    if (q.device == "tasmota1" && q.purpose == HttpRequest::Purpose::POLL)
      s.m.on_response(q, 200, R"({"StatusSTS":{"POWER1":"ON"}})", at(10, 0), s.ms);
  }
  s.m.on_esphome_event("esphome1", SseEvent{"state", R"({"id":"switch/Rele","name":"Rele","state":"ON","value":true})", ""},
                       at(10, 0), s.ms);
  for (const auto &q : s.m.take_outbox()) {
    CHECK(q.purpose != HttpRequest::Purpose::COMMAND);
    CHECK(!q.energizes);
  }
  const Device *shelly = s.m.registry().find("shelly1");
  const Device *tasmota = s.m.registry().find("tasmota1");
  const Device *esphome = s.m.registry().find("esphome1");
  CHECK(shelly != nullptr && shelly->status == DeviceStatus::NEW && shelly->links.empty());
  CHECK(tasmota != nullptr && tasmota->status == DeviceStatus::NEW && tasmota->links.empty());
  CHECK(esphome != nullptr && esphome->status == DeviceStatus::NEW && esphome->links.empty());
  CHECK(vio(shelly, "switch:0"));
  CHECK(vio(tasmota, "POWER1"));
  CHECK(vio(esphome, "switch/Rele"));
}
