#include <map>
#include <ArduinoJson.h>
#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;
namespace {
struct Memory : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &value) override {
    auto it = data.find(key); if (it == data.end()) return false;
    value = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
const char *good = R"({"rules":[{"id":"keep","when":{"kind":"light","light":"on"},"do":[{"kind":"notify","text":"fixture"}]}]})";
const char *dangling = R"({"rules":[{"id":"caller","when":{"kind":"light","light":"on"},"do":[{"kind":"rule","rule":"missing","on":true}]}]})";
ApiResponse request(Master &m, const char *method, const char *path, const std::string &body = "") {
  return m.api(method, path, "", body, at(10, 0), 1000);
}
}

TEST_CASE("referencias en reglas: referencia ausente rechaza guardado sin cambiar reglas ni almacenamiento") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(request(m, "POST", "/cp/api/rules", good).status, 200);
  const auto before = request(m, "GET", "/cp/api/rules").body;
  const auto saved = store.data;
  const auto reply = request(m, "POST", "/cp/api/rules", dangling);
  CHECK_EQ(reply.status, 400);
  CHECK(reply.body.find("missing") != std::string::npos);
  CHECK_EQ(request(m, "GET", "/cp/api/rules").body, before);
  CHECK(store.data == saved);
}

TEST_CASE("referencias en reglas: respaldo con referencia ausente no modifica ninguna seccion") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(request(m, "POST", "/cp/api/rules", good).status, 200);
  const auto before = request(m, "GET", "/cp/api/backup").body;
  const auto saved = store.data;
  JsonDocument doc, rules; CHECK(!deserializeJson(doc, before));
  CHECK(!deserializeJson(rules, dangling));
  doc["config"]["rules"].set(rules);
  doc["config"]["room"]["id"] = "otra";
  std::string proposed; serializeJson(doc, proposed);
  CHECK_EQ(request(m, "POST", "/cp/api/backup", proposed).status, 400);
  CHECK_EQ(request(m, "GET", "/cp/api/backup").body, before);
  CHECK(store.data == saved);
}

TEST_CASE("referencias en reglas: referencia futura y propia validas sobreviven guardar y reiniciar") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  const char *forward = R"({"rules":[
    {"id":"caller","when":{"kind":"light","light":"on"},"do":[{"kind":"rule","rule":"target","on":true}]},
    {"id":"target","enabled":false,"when":{"kind":"light","light":"on"},"do":[{"kind":"rule","rule":"target","on":false}]}]})";
  CHECK_EQ(request(m, "POST", "/cp/api/rules", forward).status, 200);
  const auto before = request(m, "GET", "/cp/api/rules").body;
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  CHECK_EQ(request(reboot, "GET", "/cp/api/rules").body, before);
}

// ---- validar reglas al guardar: salidas confirmadas, controladores, fases y rangos ----
namespace {
const char *rule_salida = R"({"rules":[{"id":"luz","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/aire","on":true}]}]})";
const char *controlador_clima = R"({"controllers":[{"id":"clima","name":"Clima","variable":"temp","enabled":true,"band":1,"source":{"op":"average","points":["clima1"]},"targets":[{"phase":"vege","day":24,"night":20}]}]})";
void confirmar_clima(Master &m) {
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.20", "clima1"));
  CHECK(m.registry().confirm("clima1", "clima1", "cuarto", "clima", {{"sensor/Temperatura", "clima1/temp", ""}}));
}
void confirmar_potencia(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-pot", true, 1000);
  request(m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-pot","new_id":"potencia1","room":"cuarto","kind":"potencia","links":[{"entity":"switch/Aire","key":"potencia1/aire","role":"aire"}]})");
}
std::string rule_objetivo(const char *controller, const char *day) {
  return std::string(R"({"rules":[{"id":"calor","when":{"kind":"every","minutes":1},"do":[{"kind":"target","controller":")") +
         controller + R"(","day":)" + day + "}]}]}";
}
}  // namespace

TEST_CASE("validar reglas: salida sin equipo confirmado rechaza el guardado y nombra la regla") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  request(m, "GET", "/cp/api/rules");  // primer pedido con hora: su estado inicial se guarda antes de la foto
  const auto saved = store.data;
  const auto reply = request(m, "POST", "/cp/api/rules", rule_salida);
  CHECK_EQ(reply.status, 400);
  CHECK(reply.body.find("luz") != std::string::npos);
  CHECK(reply.body.find("potencia1/aire") != std::string::npos);
  CHECK(store.data == saved);
}

TEST_CASE("validar reglas: salida de equipo confirmado se acepta") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  confirmar_potencia(m);
  CHECK_EQ(request(m, "POST", "/cp/api/rules", rule_salida).status, 200);
}

TEST_CASE("validar reglas: cambiar objetivo a controlador inexistente rechaza y nombra la regla") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  const auto reply = request(m, "POST", "/cp/api/rules", rule_objetivo("nope", "22"));
  CHECK_EQ(reply.status, 400);
  CHECK(reply.body.find("calor") != std::string::npos);
  CHECK(reply.body.find("nope") != std::string::npos);
}

TEST_CASE("validar reglas: cambiar objetivo fuera del rango de la variable rechaza") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  confirmar_clima(m);
  CHECK_EQ(request(m, "POST", "/cp/api/controllers", controlador_clima).status, 200);
  CHECK_EQ(request(m, "POST", "/cp/api/rules", rule_objetivo("clima", "22")).status, 200);
  const auto reply = request(m, "POST", "/cp/api/rules", rule_objetivo("clima", "60"));
  CHECK_EQ(reply.status, 400);
  CHECK(reply.body.find("calor") != std::string::npos);
}

TEST_CASE("validar reglas: fase inexistente en Si de fase rechaza y nombra la regla") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  const char *fase = R"({"rules":[{"id":"fase","when":{"kind":"every","minutes":1},"if":[{"kind":"phase","phase":"inexistente"}],"do":[{"kind":"notify","text":"x"}]}]})";
  const auto reply = request(m, "POST", "/cp/api/rules", fase);
  CHECK_EQ(reply.status, 400);
  CHECK(reply.body.find("fase") != std::string::npos);
  CHECK(reply.body.find("inexistente") != std::string::npos);
}

TEST_CASE("validar reglas: quitar un controlador que una regla usa da 409 con el nombre de la regla") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  confirmar_clima(m);
  CHECK_EQ(request(m, "POST", "/cp/api/controllers", controlador_clima).status, 200);
  CHECK_EQ(request(m, "POST", "/cp/api/rules", rule_objetivo("clima", "22")).status, 200);
  const auto reply = request(m, "POST", "/cp/api/controllers", R"({"controllers":[]})");
  CHECK_EQ(reply.status, 409);
  CHECK(reply.body.find("calor") != std::string::npos);
  CHECK(request(m, "GET", "/cp/api/controllers").body.find("clima") != std::string::npos);
}

TEST_CASE("validar reglas: quitar una fase que una regla usa da 409 con el nombre de la regla") {
  Memory store; Master m(&store, nullptr, nullptr); m.begin();
  const char *fase = R"({"rules":[{"id":"fase","when":{"kind":"every","minutes":1},"if":[{"kind":"phase","phase":"flora"}],"do":[{"kind":"notify","text":"x"}]}]})";
  CHECK_EQ(request(m, "POST", "/cp/api/rules", fase).status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, request(m, "GET", "/cp/api/phases").body));
  JsonArray lista = doc["phases"].as<JsonArray>();
  for (size_t i = 0; i < lista.size(); ++i) {
    if (std::string(lista[i]["name"] | "") == "flora") { lista.remove(i); break; }
  }
  std::string pedido; serializeJson(doc, pedido);
  const auto reply = request(m, "POST", "/cp/api/phases", pedido);
  CHECK_EQ(reply.status, 409);
  CHECK(reply.body.find("fase") != std::string::npos);
  CHECK(reply.body.find("flora") != std::string::npos);
}

TEST_CASE("validar reglas: arranque con regla vieja inválida la carga y avisa en config_errors") {
  Memory store;
  store.data["rules"] = R"({"rules":[{"id":"luz","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/aire","on":true}]}]})";
  Master m(&store, nullptr, nullptr); m.begin();
  CHECK(request(m, "GET", "/cp/api/rules").body.find("luz") != std::string::npos);
  bool avisa = false;
  for (const auto &e : m.config_errors())
    avisa = avisa || (e.find("luz") != std::string::npos && e.find("potencia1/aire") != std::string::npos);
  CHECK(avisa);
}
