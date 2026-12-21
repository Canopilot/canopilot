#include <map>
#include "configured_store.h"
#include "master.h"
#include "mqtt_wire.h"
#include "proto_zigbee2mqtt.h"
#include "harness.h"
#include "fakes.h"

namespace {
using namespace cp;
const std::string catalog = R"([
 {"type":"Coordinator","ieee_address":"0x00","friendly_name":"Coordinator"},
 {"type":"Router","ieee_address":"0x01","friendly_name":"zig-plug","definition":{"exposes":[
   {"type":"switch","features":[{"type":"binary","property":"state","access":7,"value_on":true,"value_off":false}]},
   {"type":"numeric","property":"power","access":1,"unit":"W"},
   {"type":"binary","property":"read_only","access":1,"value_on":"ON","value_off":"OFF"},
   {"type":"composite","property":"meter","features":[{"type":"numeric","property":"energy","access":1,"unit":"kWh"}]}]}},
 {"type":"EndDevice","ieee_address":"0x02","friendly_name":"room/clima","definition":{"exposes":[
   {"type":"numeric","property":"temperature","access":1,"unit":"°C"},
   {"type":"numeric","property":"humidity","access":1,"unit":"%"}]}}
])";
struct ZigStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &s, std::string &out) override {
    if (!data.count(s)) return false;
    out = data[s]; return true;
  }
  bool save(const std::string &s, const std::string &v) override { data[s] = v; return true; }
};
ApiResponse post(Master &m, const std::string &path, const std::string &json, uint32_t ms = 0) {
  return m.api("POST", "/cp/api/" + path, "", json, cptest::at(10, 0), ms);
}
JsonDocument get(Master &m, const std::string &path, uint32_t ms = 0) {
  JsonDocument doc; deserializeJson(doc, m.api("GET", "/cp/api/" + path, "", "", cptest::at(10, 0), ms).body); return doc;
}
void discover(Master &m) {
  m.begin();
  CHECK_EQ(post(m, "settings", R"({"mqtt_host":"localhost"})").status, 200);
  m.on_mqtt_status(true, "", 0);
  m.on_mqtt_message("zigbee2mqtt/bridge/devices", catalog, cptest::at(10, 0), 0);
}
void confirm(Master &m) {
  // Sin protección del compresor: estos tests miden el comando de Zigbee, no la espera de 3 min (eso está en test_compresor_proteccion).
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"zig-plug","cp_node":true,"kind":"plug","links":[
    {"entity":"state","key":"zig-plug/relay","role":"deshumidificador","protection":false},
    {"entity":"power","key":"zig-plug/power"},
    {"entity":"meter.energy","key":"zig-plug/energy"}]})").status, 200);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":false,"power":0})", cptest::at(10, 0), 0);
}
}  // namespace

namespace {
// Un atajo «Pausa» (deshumidificador off) sobre un enchufe Zigbee prendido; deja la orden en la cola MQTT.
void pausa_zigbee(Master &m) {
  discover(m);
  confirm(m);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true})", cptest::at(10, 0), 1000);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"zig-plug","kind":"plug","links":[{"entity":"state","key":"zig-plug/relay","role":"deshumidificador","apagar_sin_dueno":false,"protection":false}]})", 1000).status, 200);
  CHECK_EQ(post(m, "shortcuts", R"({"shortcuts":[{"id":"pausa","name":"Pausa","minutes":1,"actions":[{"target":"deshumidificador","do":"off"}]}]})", 1000).status, 200);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true})", cptest::at(10, 0), 1000);
  CHECK_EQ(post(m, "shortcut", R"({"id":"pausa"})", 1000).status, 200);
}
}  // namespace

TEST_CASE("zigbee conserva el OFF vigente y descarta el vencido") {
  for (bool vence : {false, true}) {
    ZigStore store;
    Master m(&store, nullptr, nullptr);
    pausa_zigbee(m);
    if (vence) m.tick(cptest::at(10, 1), 61000);
    const auto out = m.take_mqtt_outbox();
    CHECK_EQ(out.size(), vence ? 0U : 1U);
    if (!vence && !out.empty()) {
      CHECK_EQ(out[0].payload, R"({"state":false})");
      CHECK_EQ(out[0].command.cause, "atajo:pausa");
    }
  }
}

TEST_CASE("zigbee no publica un OFF vencido si el tick no llego") {
  // El worker MQTT toma la cola entre ticks y con su propio reloj: el plazo ya pudo vencer sin que corra update_shortcut_.
  for (bool vence : {false, true}) {
    ZigStore store;
    Master m(&store, nullptr, nullptr);
    pausa_zigbee(m);
    const auto out = m.take_mqtt_outbox(vence ? 61000U : 1000U);
    CHECK_EQ(out.size(), vence ? 0U : 1U);
  }
}

TEST_CASE("zigbee: catálogo crea NEW, omite coordinator y recorre features") {
  Master m(nullptr, nullptr, nullptr); discover(m);
  CHECK_EQ(m.registry().devices().size(), 2U);
  const auto *d = m.registry().find("zig-plug"); CHECK(d != nullptr); if (!d) return;
  CHECK(d->status == DeviceStatus::NEW); CHECK(!d->cp_node); CHECK(!d->seen_once);
  CHECK_EQ(d->zigbee_entities.size(), 4U); if (d->zigbee_entities.size() != 4U) return;
  CHECK_EQ(d->zigbee_entities[0].value_on, "true"); CHECK_EQ(d->zigbee_entities[0].value_off, "false");
  CHECK_EQ(d->zigbee_entities[1].unit, "W"); CHECK_EQ(d->zigbee_entities[3].property, "meter.energy");
  CHECK(!d->zigbee_entities[2].output); CHECK_EQ(d->zigbee_entities[2].value_on, "\"ON\"");
  CHECK_EQ(get(m, "state")["mqtt"]["devices_seen"].as<int>(), 2);
  CHECK(m.take_outbox().empty());
  DeviceGateway gateway(&m.registry()); CHECK(gateway.due(60000).empty());
}

TEST_CASE("zigbee: binary de solo lectura entra como sensor 1 0 igual que ESPHome") {
  Master m(nullptr, nullptr, nullptr); discover(m);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"zig-plug","cp_node":true,"kind":"plug","links":[
    {"entity":"state","key":"zig-plug/relay","role":"deshumidificador"},
    {"entity":"read_only","key":"zig-plug/contacto"}]})").status, 200);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":false,"read_only":"ON"})", cptest::at(10, 0), 0);
  float value = 0; CHECK(m.room().signals().get("zig-plug/contacto", 1000, value)); CHECK_NEAR(value, 1, 0.01);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":false,"read_only":"OFF"})", cptest::at(10, 5), 5000);
  CHECK(m.room().signals().get("zig-plug/contacto", 6000, value)); CHECK_NEAR(value, 0, 0.01);
}

TEST_CASE("zigbee: NEW no mete señales, observaciones ni comandos a la sala") {
  Master m(nullptr, nullptr, nullptr); discover(m);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true,"power":80})", cptest::at(10, 0), 0);
  float value = 0; bool on = false;
  CHECK(!m.room().signals().get("zig-plug/power", 0, value)); CHECK(!m.room().observed("zig-plug/relay", on));
  post(m, "manual", R"({"output":"zig-plug/relay","on":true})"); m.tick(cptest::at(10, 0), 1000);
  CHECK(m.take_mqtt_outbox().empty());
}

TEST_CASE("zigbee: comando booleano, observación y duty separados, nunca HTTP ni respaldo") {
  Master m(nullptr, nullptr, nullptr); discover(m); confirm(m);
  CHECK(!m.registry().find("zig-plug")->cp_node);
  post(m, "manual", R"({"output":"zig-plug/relay","on":true})"); m.tick(cptest::at(10, 0), 1000);
  auto out = m.take_mqtt_outbox(); CHECK_EQ(out.size(), 1U);
  if (!out.empty()) { CHECK_EQ(out[0].topic, "zigbee2mqtt/zig-plug/set"); CHECK_EQ(out[0].payload, R"({"state":true})"); }
  bool on = true; CHECK(m.room().observed("zig-plug/relay", on)); CHECK(!on);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true,"power":80,"meter":{"energy":1.25}})", cptest::at(10, 0), 1000);
  CHECK(m.room().observed("zig-plug/relay", on)); CHECK(on);
  float value = 0; CHECK(m.room().signals().get("zig-plug/power", 1000, value)); CHECK_NEAR(value, 80, 0.01);
  CHECK(m.room().signals().get("zig-plug/energy", 1000, value)); CHECK_NEAR(value, 1.25, 0.01);
  m.tick(cptest::at(10, 1), 2000);
  CHECK(!m.room().signals().get("zig-plug/relay_duty", 2000, value));  // duty necesita ventana completa de 24 h
  for (uint32_t now = 60000; now <= kDutyWindowMs; now += 60000) {
    m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true})", cptest::at(10, 0), now);
    m.tick(cptest::at(10, 0), now);
    m.take_mqtt_outbox();
  }
  CHECK(m.room().signals().get("zig-plug/relay_duty", kDutyWindowMs, value)); CHECK_NEAR(value, 100, 0.01);
  CHECK(m.take_outbox().empty()); DeviceGateway gateway(&m.registry()); CHECK(gateway.due(60000).empty());
}

TEST_CASE("zigbee: quitar un equipo prendido lo apaga") {
  Master m(nullptr, nullptr, nullptr); discover(m); confirm(m);
  post(m, "manual", R"({"output":"zig-plug/relay","on":true})"); m.tick(cptest::at(10, 0), 1000);
  m.take_mqtt_outbox();
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true})", cptest::at(10, 0), 1000);
  CHECK_EQ(post(m, "devices/remove", R"({"id":"zig-plug"})", 2000).status, 200);
  const auto out = m.take_mqtt_outbox(); CHECK_EQ(out.size(), 1U);
  if (!out.empty()) { CHECK_EQ(out[0].topic, "zigbee2mqtt/zig-plug/set"); CHECK_EQ(out[0].payload, R"({"state":false})"); }
}

TEST_CASE("zigbee: OFF, estado inválido, parcial y disponibilidad") {
  Master m(nullptr, nullptr, nullptr); discover(m); confirm(m);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"power":12})", cptest::at(10, 0), 1000);
  bool on = true; CHECK(m.room().observed("zig-plug/relay", on)); CHECK(!on);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":"TOGGLE","power":"NaN"})", cptest::at(10, 0), 1000);
  CHECK(!m.room().observed("zig-plug/relay", on));
  float value = 0; CHECK(!m.room().signals().get("zig-plug/power", 1000, value));
  m.on_mqtt_message("zigbee2mqtt/zig-plug/availability", R"({"state":"offline"})", cptest::at(10, 0), 1000);
  CHECK(m.room().alerts().device_silent("zig-plug", 1000)); CHECK(!get(m, "devices", 1000)["devices"][0]["alive"].as<bool>());
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true,"power":80})", cptest::at(10, 0), 1000);
  CHECK(!m.room().observed("zig-plug/relay", on));  // retained después de offline no lo revive
  m.on_mqtt_message("zigbee2mqtt/zig-plug/availability", "online", cptest::at(10, 0), 2000);
  CHECK(!m.room().alerts().device_silent("zig-plug", 2000)); CHECK(get(m, "devices", 2000)["devices"][0]["alive"].as<bool>());
  CHECK(!m.room().observed("zig-plug/relay", on));
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true,"power":15})", cptest::at(10, 0), 2000);
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":null,"power":null})", cptest::at(10, 0), 2000);
  CHECK(!m.room().observed("zig-plug/relay", on)); CHECK(!m.room().signals().get("zig-plug/power", 2000, value));
  for (uint32_t ms = 3000; ms <= 310000; ms += 1000) m.tick(cptest::at(10, 0), ms);
  CHECK(get(m, "devices", 310000)["devices"][0]["alive"].as<bool>());
  CHECK(!m.room().alerts().device_silent("zig-plug", 310000));
  CHECK(!m.room().signals().get("zig-plug/power", 310000, value));
}

TEST_CASE("zigbee: roles alimentan controlador y regla manda por el mismo árbitro") {
  Master m(nullptr, nullptr, nullptr); discover(m); confirm(m);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"roomclima","kind":"clima","links":[
    {"entity":"humidity","key":"clima/rh"}]})").status, 200);
  CHECK_EQ(post(m, "controllers", R"({"controllers":[{"id":"hr","variable":"rh",
    "source":{"op":"single","points":["clima"]},"targets":[{"phase":"vege","day":60,"night":60}],
    "band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})").status, 200);
  m.on_mqtt_message("zigbee2mqtt/room/clima", R"({"humidity":80})", cptest::at(10, 0), 0);
  m.tick(cptest::at(10, 0), 1000);
  auto out = m.take_mqtt_outbox(); CHECK_EQ(out.size(), 1U);
  if (!out.empty()) CHECK_EQ(out[0].payload, R"({"state":true})");
  m.on_mqtt_message("zigbee2mqtt/zig-plug", R"({"state":true})", cptest::at(10, 0), 1000);
  CHECK_EQ(post(m, "controllers", R"({"controllers":[]})", 1000).status, 200);
  CHECK_EQ(post(m, "rules", R"({"rules":[{"id":"apagar","when":{"kind":"time","at":"10:01"},
    "do":[{"kind":"switch","output":"zig-plug/relay","on":false}]}]})", 1000).status, 200);
  m.tick(cptest::at(10, 1), 2000);
  out = m.take_mqtt_outbox(); CHECK_EQ(out.size(), 1U);
  if (!out.empty()) CHECK_EQ(out[0].payload, R"({"state":false})");
}

TEST_CASE("zigbee: catálogo retained admite más de 8 equipos, repetición no duplica ni revive") {
  Master m(nullptr, nullptr, nullptr); discover(m);
  JsonDocument doc; auto list = doc.to<JsonArray>();
  for (int i = 0; i < 10; ++i) {
    auto d = list.add<JsonObject>(); d["ieee_address"] = "ieee" + std::to_string(i);
    d["friendly_name"] = "device" + std::to_string(i); d["type"] = "EndDevice";
  }
  std::string body; serializeJson(doc, body);
  m.on_mqtt_message("zigbee2mqtt/bridge/devices", body, cptest::at(10, 0), 0);
  m.on_mqtt_message("zigbee2mqtt/bridge/devices", body, cptest::at(10, 0), 0);
  CHECK_EQ(m.registry().devices().size(), 12U); CHECK(!m.registry().find("device9")->seen_once);
  CHECK(m.registry().discovered(DriverKind::ESPHOME, "127.0.0.2", "node", false, 0));
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"zig-plug","links":[{"entity":"missing","key":"p/missing"}]})").status, 400);
}

TEST_CASE("zigbee: desconexión invalida observación y sensores y descarta ON pendiente") {
  Master m(nullptr, nullptr, nullptr); discover(m); confirm(m);
  post(m, "manual", R"({"output":"zig-plug/relay","on":true})"); m.tick(cptest::at(10, 0), 1000);
  m.on_mqtt_message("zigbee2mqtt/zig-plug/availability", R"({"state":"offline"})", cptest::at(10, 0), 1000);
  CHECK(m.take_mqtt_outbox().empty());  // ON preparado antes de offline tampoco sale
  m.on_mqtt_status(false, "MQTT TCP connection failed", 1000);
  CHECK(m.take_mqtt_outbox().empty());
  bool on = false; float value = 0;
  CHECK(!m.room().observed("zig-plug/relay", on)); CHECK(!m.room().signals().get("zig-plug/power", 1000, value));
  CHECK(m.room().alerts().device_silent("zig-plug", 1000));
  CHECK(!get(m, "state")["mqtt"]["connected"].as<bool>());
}

TEST_CASE("zigbee: traza de cola al cortar el broker y reconectar") {
  JsonDocument devices;
  CHECK(!deserializeJson(devices, catalog));
  devices[1]["definition"]["exposes"].as<JsonArray>().add(
      serialized(R"({"type":"binary","property":"aux","access":7,"value_on":"ON","value_off":"OFF"})"));
  std::string bridge;
  serializeJson(devices, bridge);
  const auto wall = cptest::at(10, 0);
  const std::string retained = R"({"state":false,"aux":"ON","power":12})";
  auto prepare = [&](Master &m) {
    m.begin();
    CHECK_EQ(post(m, "settings", R"({"mqtt_host":"127.0.0.1"})").status, 200);
    m.on_mqtt_status(true, "", 0);
    m.on_mqtt_message("zigbee2mqtt/bridge/devices", bridge, wall, 0);
    CHECK_EQ(post(m, "devices/confirm", R"({"id":"zig-plug","kind":"plug","links":[
      {"entity":"state","key":"zig-plug/relay","role":"ventilador"},
      {"entity":"aux","key":"zig-plug/aux","apagar_sin_dueno":false},
      {"entity":"power","key":"zig-plug/power"}]})").status, 200);
    m.on_mqtt_message("zigbee2mqtt/zig-plug", retained, wall, 0);
    CHECK_EQ(post(m, "manual", R"({"output":"zig-plug/relay","on":true})", 1000).status, 200);
    m.tick(wall, 1000);
    CHECK_EQ(post(m, "manual", R"({"output":"zig-plug/aux","on":false})", 2000).status, 200);
    m.tick(wall, 2000);
  };

  JsonDocument trace;
  auto publishes = [&](const char *stage, Master &m) {
    const auto batch = m.take_mqtt_outbox();
    auto entries = trace[stage].to<JsonArray>();
    for (const auto &publish : batch) {
      auto entry = entries.add<JsonObject>();
      entry["topic"] = publish.topic;
      entry["payload"] = publish.payload;
      entry["output"] = publish.command.output;
      entry["cause"] = publish.command.cause;
    }
  };
  auto snapshot = [&](const char *stage, Master &m, uint32_t now) {
    auto row = trace[stage].to<JsonObject>();
    bool on = false;
    float power = 0;
    for (const char *key : {"zig-plug/relay", "zig-plug/aux"}) {
      if (m.room().observed(key, on)) row[key] = on;
      else row[key] = nullptr;
    }
    if (m.room().signals().get("zig-plug/power", now, power)) row["power"] = power;
    else row["power"] = nullptr;
    row["offline"] = m.room().alerts().device_silent("zig-plug", now);
    row["connected"] = get(m, "state", now)["mqtt"]["connected"].as<bool>();
  };

  Master control(nullptr, nullptr, nullptr);
  prepare(control);
  publishes("cola_sin_corte", control);
  Master cut(nullptr, nullptr, nullptr);
  prepare(cut);
  snapshot("antes", cut, 2000);
  cut.on_mqtt_status(false, "corte de prueba", 3000);
  snapshot("desconectado", cut, 3000);
  // El primer drenaje es con el transporte conectado y antes del catálogo retained:
  // drenarla sin conexión o tras el catálogo escondería una falta de purga en el corte.
  cut.on_mqtt_status(true, "", 4000);
  publishes("al_reconectar", cut);
  cut.on_mqtt_message("zigbee2mqtt/bridge/devices", bridge, wall, 4000);
  cut.on_mqtt_message("zigbee2mqtt/zig-plug", retained, wall, 4000);
  snapshot("retained", cut, 4000);
  cut.tick(wall, 5000);
  publishes("tras_tick", cut);

  CHECK_EQ(trace["cola_sin_corte"].size(), 2U);
  CHECK_EQ(trace["cola_sin_corte"][0]["payload"].as<std::string>(), R"({"state":true})");
  CHECK_EQ(trace["cola_sin_corte"][1]["payload"].as<std::string>(), R"({"aux":"OFF"})");
  CHECK_EQ(trace["al_reconectar"].size(), 0U);
  CHECK(trace["desconectado"]["zig-plug/relay"].isNull());
  CHECK(trace["desconectado"]["zig-plug/aux"].isNull());
  CHECK(trace["desconectado"]["power"].isNull());
  CHECK(trace["desconectado"]["offline"].as<bool>());
  CHECK(!trace["desconectado"]["connected"].as<bool>());
  CHECK(trace["retained"] == trace["antes"]);
  CHECK_EQ(trace["tras_tick"].size(), 2U);
  CHECK_EQ(trace["tras_tick"][0]["payload"].as<std::string>(), R"({"aux":"OFF"})");
  CHECK_EQ(trace["tras_tick"][1]["payload"].as<std::string>(), R"({"state":true})");

  std::string line;
  serializeJson(trace, line);
  std::printf("traza-zigbee %s\n", line.c_str());
}


TEST_CASE("zigbee: settings mascaran y conservan password, validan puerto y topic") {
  ZigStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, "settings", R"({"mqtt_host":"localhost","mqtt_user":"sim","mqtt_password":"fixture"})").status, 200);
  CHECK_EQ(get(m, "settings")["mqtt_password"].as<std::string>(), "***");
  CHECK_EQ(post(m, "settings", R"({"mqtt_password":"***"})").status, 200);
  CHECK_EQ(m.settings().mqtt_password, "fixture"); CHECK_EQ(m.settings().mqtt_port, 1883);
  for (const char *invalid : {R"({"mqtt_port":0})", R"({"mqtt_port":65536})", R"({"mqtt_port":1.5})",
       R"({"mqtt_host":true})", R"({"mqtt_base_topic":"z/#"})", R"({"mqtt_base_topic":""})"})
    CHECK_EQ(post(m, "settings", invalid).status, 400);
  CHECK_EQ(post(m, "settings", R"({"mqtt_password":""})").status, 200);
  CHECK(m.settings().mqtt_password.empty());
}

TEST_CASE("zigbee: el driver procesa mensajes y publica sin Master") {
  DeviceRegistry registry;
  DeviceGateway gateway(&registry);
  Room room(nullptr, nullptr, nullptr);
  MasterSettings settings;
  settings.mqtt_host = "127.0.0.1";
  Zigbee2Mqtt zigbee(registry, gateway, room, settings);
  const auto wall = cptest::at(10, 0);
  const char *bridge = "zigbee2mqtt/bridge/devices";
  const char *state = "zigbee2mqtt/zig-plug";
  CHECK(zigbee.on_message(bridge, catalog, wall, 0) == Zigbee2Mqtt::Applied::CATALOG);
  CHECK(registry.confirm("zig-plug", "zig-plug", "sala", "plug", {{"state", "zig-plug/relay", "ventilador"}}));
  const auto *device = registry.find("zig-plug");
  CHECK(device && !device->links.empty());
  if (!device || device->links.empty()) return;
  const auto &link = device->links.front();
  Command command;
  command.output = link.key;
  command.on = true;
  std::string reason;
  CHECK(!zigbee.enqueue(*device, link, command, reason));
  zigbee.on_status(true, "", 1000);
  CHECK(zigbee.on_message(state, R"({"state":false})", wall, 1000) != Zigbee2Mqtt::Applied::CATALOG);
  CHECK(zigbee.alive(*device, 1000));
  CHECK(zigbee.enqueue(*device, link, command, reason));
  command.on = false;
  CHECK(zigbee.enqueue(*device, link, command, reason));
  auto batch = zigbee.take_outbox();
  CHECK_EQ(batch.size(), 1U);
  if (!batch.empty()) CHECK_EQ(batch.front().payload, R"({"state":false})");

  CHECK(zigbee.enqueue(*device, link, command, reason));
  zigbee.on_message("zigbee2mqtt/zig-plug/availability", "offline", wall, 2000);
  CHECK(!zigbee.alive(*device, 2000));
  batch = zigbee.take_outbox();
  CHECK_EQ(batch.size(), 1U);
  if (!batch.empty()) CHECK_EQ(batch.front().payload, R"({"state":false})");

  CHECK(zigbee.enqueue(*device, link, command, reason));
  zigbee.on_status(false, "corte de prueba", 3000);
  zigbee.on_status(true, "", 4000);
  CHECK(zigbee.take_outbox().empty());
  zigbee.on_message("zigbee2mqtt/zig-plug/availability", "online", wall, 4000);
  zigbee.on_message(state, R"({"state":false})", wall, 4000);
  command.on = true;
  CHECK(zigbee.enqueue(*device, link, command, reason));
  CHECK(zigbee.on_message(bridge, "{}", wall, 5000) != Zigbee2Mqtt::Applied::CATALOG);
  batch = zigbee.take_outbox();
  CHECK_EQ(batch.size(), 1U);
  if (!batch.empty()) CHECK_EQ(batch.front().topic, "zigbee2mqtt/zig-plug/set");
  CHECK(zigbee.enqueue(*device, link, command, reason));
  CHECK(zigbee.on_message(bridge, catalog, wall, 5000) == Zigbee2Mqtt::Applied::CATALOG);
  CHECK(zigbee.take_outbox().empty());
}

TEST_CASE("zigbee: persistencia de identidad links y exposes y renombre de friendly_name") {
  ZigStore store; Master m(&store, nullptr, nullptr); discover(m); confirm(m);
  Master restored(&store, nullptr, nullptr); restored.begin();
  const auto *d = restored.registry().find("zig-plug"); CHECK(d != nullptr); if (!d) return;
  CHECK(d->status == DeviceStatus::CONFIRMED); CHECK_EQ(d->zigbee_entities.size(), 4U); CHECK(!d->seen_once);
  CHECK(!d->zigbee_entities[2].output); CHECK_EQ(d->zigbee_entities[2].value_on, "\"ON\"");
  std::string renamed = catalog;
  renamed.replace(renamed.find("zig-plug"), 8, "new-plug");
  restored.on_mqtt_status(true, "", 0);
  restored.on_mqtt_message("zigbee2mqtt/bridge/devices", renamed, cptest::at(10, 0), 0);
  CHECK_EQ(restored.registry().devices().size(), 2U); CHECK_EQ(restored.registry().find("zig-plug")->name, "new-plug");
  restored.on_mqtt_message("zigbee2mqtt/new-plug", R"({"state":false})", cptest::at(10, 0), 0);
  post(restored, "manual", R"({"output":"zig-plug/relay","on":true})"); restored.tick(cptest::at(10, 0), 1000);
  auto out = restored.take_mqtt_outbox(); CHECK_EQ(out.size(), 1U);
  if (!out.empty()) CHECK_EQ(out[0].topic, "zigbee2mqtt/new-plug/set");
}

TEST_CASE("zigbee: base configurable y slash en friendly_name, sensor numeric con unidad") {
  Master m(nullptr, nullptr, nullptr); discover(m);
  CHECK_EQ(post(m, "settings", R"({"mqtt_base_topic":"sala/z2m"})").status, 200);
  m.on_mqtt_status(true, "", 0);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"roomclima","kind":"clima","links":[
    {"entity":"temperature","key":"clima/temp"},{"entity":"humidity","key":"clima/rh"}]})").status, 200);
  m.on_mqtt_message("zigbee2mqtt/room/clima", R"({"temperature":90})", cptest::at(10, 0), 0);
  float value = 0; CHECK(!m.room().signals().get("clima/temp", 0, value));
  m.on_mqtt_message("sala/z2m/room/clima", R"({"temperature":24,"humidity":60})", cptest::at(10, 0), 0);
  CHECK(m.room().signals().get("clima/temp", 0, value)); CHECK_NEAR(value, 24, 0.01);
  CHECK(m.room().signals().get("clima/rh", 0, value)); CHECK_NEAR(value, 60, 0.01);
  CHECK(!m.room().signals().get("clima/temp", kDefaultSignalMaxAgeMs + 1, value));
}

TEST_CASE("zigbee: valores ON OFF string numeric y composite mantienen tipo JSON") {
  ZigbeeEntity e{"state", true, "", "\"ON\"", "\"OFF\""};
  CHECK_EQ(zigbee_command(e, true), R"({"state":"ON"})"); CHECK_EQ(zigbee_command(e, false), R"({"state":"OFF"})");
  e = {"relay.state", true, "", "1", "0"};
  CHECK_EQ(zigbee_command(e, true), R"({"relay":{"state":1}})");
}

TEST_CASE("zigbee: ESP32 sin transporte declara supported false y no envía") {
  Master m(nullptr, nullptr, nullptr); discover(m); confirm(m); m.set_mqtt_supported(false);
  m.on_mqtt_status(true, "", 0);
  CHECK(!get(m, "settings")["mqtt"]["supported"].as<bool>());
  CHECK(!get(m, "settings")["mqtt"]["connected"].as<bool>());
  post(m, "manual", R"({"output":"zig-plug/relay","on":true})"); m.tick(cptest::at(10, 0), 1000);
  CHECK(m.take_mqtt_outbox().empty());
}

TEST_CASE("mqtt: CONNECT 3.1.1 clean session auth y SUBSCRIBE QoS0") {
  std::string buffer = mqtt::connect("canopilot-test", "sim", "fixture", 30);
  mqtt::Packet p; CHECK_EQ(mqtt::extract(buffer, p), 1); CHECK_EQ(p.header, 0x10);
  size_t pos = 0; std::string value;
  CHECK(mqtt::read_string(p.body, pos, value)); CHECK_EQ(value, "MQTT");
  CHECK_EQ(static_cast<uint8_t>(p.body[pos]), 4); CHECK_EQ(static_cast<uint8_t>(p.body[pos + 1]), 0xC2);
  pos += 4;
  CHECK(mqtt::read_string(p.body, pos, value)); CHECK_EQ(value, "canopilot-test");
  CHECK(mqtt::read_string(p.body, pos, value)); CHECK_EQ(value, "sim");
  CHECK(mqtt::read_string(p.body, pos, value)); CHECK_EQ(value, "fixture"); CHECK_EQ(pos, p.body.size());
  buffer = mqtt::subscribe("zigbee2mqtt/#"); CHECK_EQ(mqtt::extract(buffer, p), 1); CHECK_EQ(p.header, 0x82);
  pos = 2; CHECK(mqtt::read_string(p.body, pos, value)); CHECK_EQ(value, "zigbee2mqtt/#"); CHECK_EQ(p.body.back(), '\0');
}

TEST_CASE("mqtt: fragmentación coalescencia retained y límite de frame") {
  const auto frame = mqtt::publish("zigbee2mqtt/bridge/devices", std::string(200, 'x'), true);
  std::string buffer; mqtt::Packet p;
  for (size_t i = 0; i < frame.size(); ++i) {
    buffer += frame[i]; CHECK_EQ(mqtt::extract(buffer, p), i + 1 == frame.size() ? 1 : 0);
  }
  std::string topic, payload; CHECK(mqtt::publication(p, topic, payload)); CHECK_EQ(payload.size(), 200U);
  buffer = mqtt::frame(0xD0, "") + mqtt::publish("z/a", "{}");
  CHECK_EQ(mqtt::extract(buffer, p), 1); CHECK_EQ(p.header, 0xD0);
  CHECK_EQ(mqtt::extract(buffer, p), 1); CHECK(mqtt::publication(p, topic, payload)); CHECK(buffer.empty());
  buffer = std::string("\x30\xff\xff\xff\xff", 5); CHECK_EQ(mqtt::extract(buffer, p), -1);
  buffer = mqtt::frame(0x32, "bad"); CHECK_EQ(mqtt::extract(buffer, p), 1); CHECK(!mqtt::publication(p, topic, payload));
  CHECK(mqtt::publish("z/#", "bad").empty()); CHECK(mqtt::frame(0x30, std::string(mqtt::kMaxPacket + 1, 'x')).empty());
}

TEST_CASE("mqtt: QoS 0 PUBLISH rechaza DUP") {
  std::string body; mqtt::string_field(body, "z/a"); body += "{}";
  std::string buffer = mqtt::frame(0x38, body); mqtt::Packet packet;
  std::string topic, payload;
  CHECK_EQ(mqtt::extract(buffer, packet), 1);
  CHECK(!mqtt::publication(packet, topic, payload));
}
