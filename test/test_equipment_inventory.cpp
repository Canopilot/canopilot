// Inventario por conexión: no confundir ausencia de entidad con un sensor sin lectura.
#include <ArduinoJson.h>
#include <map>
#include "configured_store.h"
#include "harness.h"
#include "master.h"
#include "../sim/master_host/sse_connections.h"
using namespace cp;
namespace {
struct InventoryStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
ApiResponse request(Master &m, const char *method, const char *path, const char *body = "") {
  return m.api(method, std::string("/cp/api/") + path, "", body, {}, 20000);
}
JsonDocument json(const ApiResponse &r) { JsonDocument d; CHECK(!deserializeJson(d, r.body)); return d; }
void setup(Master &m);
}
TEST_CASE("equipment inventory: master PC hace un inventario nuevo al reconectar el SSE") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  pc::SseConnections connections;
  uint32_t now = 1000;
  const auto receive = [&](const SseEvent &event, uint32_t connection) {
    m.on_esphome_event("node", event, {}, now, connection);
  };
  auto old = connections.open(receive);
  old.feed("id: 1\nevent: ping\ndata: {}\n\nevent: state\ndata: {\"id\":\"switch/Salida 1\",\"value\":false}\n\n");
  now += 10000;
  old.feed("event: ping\ndata: {}\n\n");
  CHECK(json(request(m, "GET", "devices"))["devices"][0]["inventory"]["known"].as<bool>());
  auto replacement = connections.open(receive);
  replacement.feed("id: 1\nevent: ping\ndata: {}\n\nevent: state\ndata: {\"id\":\"switch/Salida 8\",\"value\":false}\n\n");
  now += 10000;
  replacement.feed("event: ping\ndata: {}\n\n");
  auto devices = json(request(m, "GET", "devices"));
  auto d = devices["devices"][0];
  CHECK(!d["links"][2]["present"].as<bool>());
  CHECK_EQ(d["seen"].size(), 1U);
  CHECK_EQ(d["inventory"]["new_outputs"][0].as<std::string>(), "switch/Salida 8");
  CHECK_EQ(json(request(m, "GET", "state"))["outputs"].size(), 0U);
}
TEST_CASE("equipment inventory: reconectar con el piso del nodo en 240 o 300 libera el compresor sin GET ni POST del piso") {
  for (const char *minimum : {"240", "300"}) {
    InventoryStore s; Master m(&s, nullptr, nullptr);
    m.begin();
    CHECK_EQ(request(m, "POST", "devices/add", R"({"id":"node","driver":"esphome","host":"192.0.2.1"})").status, 200);
    CHECK_EQ(request(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"switch/Salida 1","key":"node/gas","role":"deshumidificador","protection":true}]})").status, 200);
    pc::SseConnections connections;
    uint32_t now = 1000;
    const auto receive = [&](const SseEvent &event, uint32_t connection) {
      m.on_esphome_event("node", event, {}, now, connection);
    };
    // Volcado inicial con piso 0: la salida queda bloqueada y no se escribe nada.
    auto first = connections.open(receive);
    first.feed("event: state\ndata: {\"id\":\"number/Salida 1 piso apagado\",\"value\":0}\n\nevent: state\ndata: {\"id\":\"switch/Salida 1\",\"value\":false}\n\n");
    now += 10000;
    first.feed("event: ping\ndata: {}\n\n");
    CHECK(m.room().output_waiting_protection("node/gas"));
    // Reconexión con volcado completo: el piso del nodo ya cumple el mínimo, se libera y no hay GET ni POST del piso.
    auto second = connections.open(receive);
    second.feed(std::string("event: state\ndata: {\"id\":\"number/Salida 1 piso apagado\",\"value\":") + minimum +
                "}\n\nevent: state\ndata: {\"id\":\"switch/Salida 1\",\"value\":false}\n\n");
    now += 10000;
    second.feed("event: ping\ndata: {}\n\n");
    CHECK(!m.room().output_waiting_protection("node/gas"));
    for (const auto &pedido : m.take_outbox()) CHECK(pedido.path.find("/number/") == std::string::npos);
  }
}
namespace {
void setup(Master &m) {
  m.begin();
  CHECK_EQ(request(m, "POST", "devices/add", R"({"id":"node","driver":"esphome","host":"192.0.2.1"})").status, 200);
  auto confirmed = request(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"sensor/T","key":"p/temp"},{"entity":"sensor/H","key":"p/rh"},{"entity":"switch/Salida 1","key":"node/gas","role":"extractor"}]})");
  CHECK_EQ(confirmed.status, 200);
}
void state(Master &m, const char *entity, uint32_t connection, uint32_t ms = 1000) {
  m.on_esphome_event("node", {"state", std::string("{\"id\":\"") + entity + "\",\"value\":25}", ""}, {}, ms, connection);
}
void end(Master &m, uint32_t connection, uint32_t ms = 12000) {
  m.on_esphome_event("node", {"ping", "{}", ""}, {}, ms, connection);
}
}
TEST_CASE("equipment inventory: misma IP reconstruye catalogo sin borrar links y distingue desconocido") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK(json(request(m, "GET", "devices"))["devices"][0]["links"][0]["present"].isNull());
  state(m, "sensor/T", 1); state(m, "sensor/H", 1); end(m, 1);
  auto first = json(request(m, "GET", "devices"));
  CHECK(first["devices"][0]["inventory"]["known"].as<bool>());
  CHECK(first["devices"][0]["links"][1]["present"].as<bool>());
  state(m, "sensor/T", 2, 15000); state(m, "sensor/Nuevo", 2, 15000);
  auto pending = json(request(m, "GET", "devices"));
  CHECK(pending["devices"][0]["inventory"]["collecting"].as<bool>());
  CHECK(pending["devices"][0]["links"][1]["present"].isNull());
  end(m, 2, 26000);
  auto second = json(request(m, "GET", "devices")); auto d = second["devices"][0];
  CHECK(!d["links"][1]["present"].as<bool>());
  CHECK_EQ(d["inventory"]["added"][0].as<std::string>(), "sensor/Nuevo");
  CHECK_EQ(d["inventory"]["missing"][0].as<std::string>(), "sensor/H");
  CHECK_EQ(m.registry().find("node")->links.size(), 3U);
  CHECK_EQ(d["seen"].size(), 2U);
}
TEST_CASE("equipment inventory: apagar sale siempre, prender se frena durante la recoleccion o con la entidad ausente") {
  DeviceRegistry reg; DeviceGateway gw(&reg);
  reg.add_manual(DriverKind::ESPHOME, "192.0.2.9", "n", 80);
  CHECK(reg.confirm("n", "", "cuarto", "potencia", {{"switch/Salida 1", "n/gas", "extractor"}}));
  Device *d = reg.find("n");
  Command c; c.output = "n/gas";
  HttpRequest r;
  const auto con = [&](bool on) { c.on = on; return gw.build_command(c, r); };
  // (a) recolectando con inventario previo: off sale, on se rechaza.
  d->inventory_known = true; d->inventory_previous_known = true; d->inventory_collecting = true;
  d->seen_entities = {"switch/Salida 1"};
  CHECK(con(false));
  CHECK(!con(true));
  // (b) inventario completo pero entidad ausente: off sale, on se rechaza.
  d->inventory_collecting = false; d->seen_entities = {"sensor/Otro"};
  CHECK(con(false));
  CHECK(!con(true));
  // Con la entidad presente prende normal.
  d->seen_entities = {"switch/Salida 1"};
  CHECK(con(true));
}
TEST_CASE("equipment inventory: limpieza selectiva exige inventario y conserva los presentes") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK_EQ(request(m, "POST", "devices/prune", R"({"id":"node"})").status, 409);
  state(m, "sensor/T", 1); end(m, 1);
  CHECK_EQ(request(m, "POST", "devices/prune", R"({"id":"node","entities":["sensor/T"]})").status, 400);
  CHECK_EQ(request(m, "POST", "devices/prune", R"({"id":"node","entities":["sensor/Inexistente"]})").status, 400);
  CHECK_EQ(request(m, "POST", "devices/prune", R"({"id":"node","entities":["sensor/H"]})").status, 200);
  CHECK_EQ(m.registry().find("node")->links.size(), 2U);
  CHECK_EQ(m.registry().find("node")->links[1].entity, "switch/Salida 1");
  Master reboot(&s, nullptr, nullptr); reboot.begin();
  CHECK_EQ(reboot.registry().find("node")->links.size(), 2U);
}
TEST_CASE("equipment inventory: quitar informa impacto transitivo y virtual conserva referencia ausente") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK_EQ(request(m, "POST", "virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["p"]},{"id":"top","op":"max","points":["v"]}]})").status, 200);
  auto devices = json(request(m, "GET", "devices")); auto impact = devices["devices"][0]["remove_impact"];
  CHECK_EQ(impact["signals"].size(), 2U); CHECK_EQ(impact["outputs"].size(), 1U);
  CHECK_EQ(impact["virtuals"].size(), 2U);
  CHECK_EQ(request(m, "POST", "devices/remove", R"({"id":"node"})").status, 200);
  auto virtuals = json(request(m, "GET", "virtuals"));
  CHECK_EQ(virtuals["virtuals"][0]["points"][0].as<std::string>(), "p");
  CHECK_EQ(virtuals["virtuals"][0]["missing_points"][0].as<std::string>(), "p");
  CHECK_EQ(virtuals["virtuals"][1]["missing_points"][0].as<std::string>(), "v");
}
TEST_CASE("equipment inventory: limpieza no renombra historia ni virtuales y tolera referencias ausentes guardadas") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK_EQ(request(m, "POST", "virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["p"]}]})").status, 200);
  state(m, "sensor/Otro", 1); end(m, 1);
  CHECK_EQ(request(m, "POST", "devices/prune", R"({"id":"node"})").status, 200);
  CHECK_EQ(m.registry().find("node")->links.size(), 0U);
  auto v =json(request(m, "GET", "virtuals"));
  CHECK_EQ(v["virtuals"][0]["missing_points"][0].as<std::string>(), "p");
  CHECK_EQ(request(m, "POST", "virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["p"]}]})").status, 200);
  CHECK_EQ(request(m, "POST", "virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["inventado"]}]})").status, 400);
}
TEST_CASE("equipment inventory: salida ausente sale del estado y manual y exige revisar sus referencias") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK_EQ(request(m, "POST", "rules", R"({"rules":[{"id":"relay","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"node/gas","on":true}]}]})").status, 200);
  CHECK_EQ(request(m, "POST", "manual", R"({"output":"node/gas","on":true})").status, 200);
  state(m, "sensor/T", 1); end(m, 1);
  CHECK_EQ(json(request(m, "GET", "state"))["outputs"].size(), 0U);
  CHECK_EQ(request(m, "POST", "manual", R"({"output":"node/gas","on":true})").status, 409);
  auto rules = json(request(m, "GET", "rules"));
  CHECK(rules["rules"][0]["review"].as<bool>());
  CHECK(!rules["rules"][0]["enabled"].as<bool>());
  state(m, "switch/Salida 1", 2, 30000); end(m, 2, 42000);
  CHECK_EQ(json(request(m, "GET", "state"))["outputs"].size(), 1U);
  CHECK(json(request(m, "GET", "rules"))["rules"][0]["review"].as<bool>());
}
TEST_CASE("el inventario completo avisa si desaparece una función o su sensor") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK_EQ(request(m, "POST", "controllers", R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["p"]},"targets":[{"phase":"vege","day":60,"night":60}],"band":5}]})").status, 200);
  state(m, "sensor/T", 1); state(m, "sensor/H", 1); state(m, "switch/Salida 1", 1); end(m, 1);
  CHECK_EQ(json(request(m, "GET", "alerts"))["active"].size(), 0U);
  state(m, "sensor/T", 2, 15000);
  CHECK_EQ(json(request(m, "GET", "alerts"))["active"].size(), 0U);
  end(m, 2, 18000);
  const auto alerts = json(request(m, "GET", "alerts"));
  std::set<std::string> keys;
  for (auto alert : alerts["active"].as<JsonArrayConst>()) {
    CHECK_EQ(alert["ref"][0].as<std::string>(), "reasignar");
    CHECK_EQ(alert["ref"][1].as<std::string>(), "node");
    keys.insert(alert["key"].as<std::string>());
  }
  CHECK(keys.count("inventario-salida:node/gas") == 1);
  CHECK(keys.count("inventario-sensor:p/rh") == 1);
  state(m, "sensor/T", 3, 19000); state(m, "sensor/H", 3, 19000); state(m, "switch/Salida 1", 3, 19000);
  end(m, 3, 22000);
  CHECK_EQ(json(request(m, "GET", "alerts"))["active"].size(), 0U);
}
TEST_CASE("equipment inventory: no_use explicito oculta incluso con rotulo y conserva apagado sin dueno") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  CHECK_EQ(request(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"switch/Salida 1","key":"node/gas","label":"Reserva","role":"","no_use":true}]})").status, 200);
  CHECK_EQ(json(request(m, "GET", "state"))["outputs"].size(), 0U);
  CHECK_EQ(request(m, "POST", "manual", R"({"output":"node/gas","on":true})").status, 409);
  CHECK_EQ(request(m, "POST", "rules", R"({"rules":[{"id":"relay","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"node/gas","on":true}]}]})").status, 400);
  m.take_outbox();
  m.on_esphome_event("node", {"state", R"({"id":"switch/Salida 1","state":"ON","value":true})", ""}, {}, 1000);
  m.tick({}, 1100);
  bool off = false;
  for (const auto &r : m.take_outbox()) if (r.output == "node/gas" && !r.energizes) off = true;
  CHECK(off);
  Master reboot(&s, nullptr, nullptr); reboot.begin();
  CHECK_EQ(json(request(reboot, "GET", "state"))["outputs"].size(), 0U);
}

TEST_CASE("equipment inventory: Tasmota sólo reemplaza su inventario con Status 11 completo") {
  InventoryStore s; Master m(&s, nullptr, nullptr); m.begin();
  CHECK_EQ(request(m, "POST", "devices/add", R"({"id":"relays","driver":"tasmota","host":"192.0.2.2"})").status, 200);
  CHECK_EQ(request(m, "POST", "devices/confirm", R"({"id":"relays","links":[{"entity":"POWER","key":"relays/1"},{"entity":"POWER2","key":"relays/2"}]})").status, 200);
  HttpRequest poll;
  poll.purpose = HttpRequest::Purpose::POLL;
  poll.host = "192.0.2.2";
  poll.device = "relays";
  poll.path = "/cm?cmnd=Status%2011";
  m.on_response(poll, 200, R"({"StatusSTS":{"POWER1":"OFF","POWER2":"OFF"}})", {}, 1000);
  CHECK_EQ(json(request(m, "GET", "state"))["outputs"].size(), 2U);
  m.on_response(poll, 200, R"({"StatusSTS":{"POWER1":"OFF","POWER3":"OFF"}})", {}, 2000);
  CHECK_EQ(json(request(m, "GET", "state"))["outputs"].size(), 1U);
  auto devices = json(request(m, "GET", "devices"));
  CHECK_EQ(devices["devices"][0]["inventory"]["missing"][0].as<std::string>(), "POWER2");
  CHECK_EQ(devices["devices"][0]["inventory"]["new_outputs"][0].as<std::string>(), "POWER3");
  m.on_response(poll, 200, R"({"POWER2":"ON"})", {}, 3000);
  CHECK_EQ(request(m, "POST", "manual", R"({"output":"relays/2","on":true})").status, 409);
}

TEST_CASE("primera zona aplica el máximo sugerido y conserva un límite existente") {
  for (float maximum : {0.0f, 180.0f}) {
    InventoryStore store; Master m(&store, nullptr, nullptr); m.begin();
    CHECK_EQ(request(m, "POST", "devices/add", R"({"id":"riego","driver":"esphome","host":"192.0.2.1"})").status, 200);
    const auto number = [&](const char *name, float value) {
      m.on_esphome_event("riego", {"state", std::string("{\"id\":\"number/") + name +
          "\",\"value\":" + std::to_string(value) + ",\"min_value\":0,\"max_value\":3600,\"step\":1}", ""}, {}, 1000);
    };
    number("Zona min abierta", 150.0f);
    if (maximum > 0) number("Zona max abierta", maximum);
    const auto confirm = [&]() {
      return request(m, "POST", "devices/confirm", R"({"id":"riego","kind":"riego","links":[{"entity":"switch/Zona 1","key":"riego/zona1","role":"zona1"}]})");
    };
    CHECK_EQ(confirm().status, 200);
    if (maximum == 0) number("Zona max abierta", maximum);
    size_t sent = 0;
    for (const auto &r : m.take_outbox())
      if (r.path.find("/number/Zona%20max%20abierta/set?value=150") != std::string::npos) ++sent;
    CHECK_EQ(sent, maximum == 0 ? 1U : 0U);
    CHECK_EQ(confirm().status, 200);
    for (const auto &r : m.take_outbox()) CHECK(r.path.find("Zona%20max%20abierta/set") == std::string::npos);
  }
}
// UX p13 (8): el master publica por función lo que no ejecutaría (links[].impediment); la web no copia la regla.
TEST_CASE("equipment impediment: el master dice por función por qué no la prendería") {
  InventoryStore s; Master m(&s, nullptr, nullptr); setup(m);
  const auto impedimento = [&](size_t i) {
    auto d = json(request(m, "GET", "devices"));
    auto v = d["devices"][0]["links"][i]["impediment"];
    return v.isNull() ? std::string("null") : v.as<std::string>();
  };
  CHECK_EQ(impedimento(2), "null");
  CHECK_EQ(impedimento(0), "null");
  m.registry().find("node")->links[2].role = "co2_valvula";
  CHECK_EQ(impedimento(2), "co2_sensor");
  m.on_esphome_event("node", {"state", R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":"CH3","option":["CH1","CH2","CH3"],"entity_category":1})", ""}, {}, 1000, 1);
  CHECK_EQ(impedimento(2), "valve_port");
  m.registry().find("node")->links[2].role = "extractor";
  state(m, "sensor/T", 1); end(m, 1);
  CHECK_EQ(impedimento(2), "absent");
  CHECK_EQ(impedimento(0), "null");
}
