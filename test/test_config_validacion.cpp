#include <ArduinoJson.h>
#include <map>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
namespace {
struct ConfigStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  unsigned writes{0};
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    ++writes; data[key] = value; return true;
  }
};
ApiResponse api(Master &m, const char *method, const char *path, const std::string &body = "") {
  return m.api(method, std::string("/cp/api/") + path, "", body, cptest::at(10, 0), 1000);
}
std::string dump(const JsonDocument &doc) { std::string s; serializeJson(doc, s); return s; }
JsonDocument parse(const std::string &s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
void equipment(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.80", "node", false, 1000);
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"node","links":[
    {"entity":"sensor/T","key":"p/temp"},{"entity":"sensor/HR","key":"p/rh"},
    {"entity":"sensor/Lux","key":"lux/lux"},{"entity":"sensor/WiFi","key":"node/rssi"},
    {"entity":"sensor/5 V","key":"node/rail"},{"entity":"binary_sensor/Puerta","key":"node/door"},
    {"entity":"switch/Salida","key":"out/switch"},{"entity":"light/Dim","key":"out/dim","role":"luz"},
    {"entity":"light/Fija","key":"out/fixed","role":"luz","dimmable":false},
    {"entity":"climate/Aire","key":"out/ir"}]} )").status, 200);
}
std::string controller(const char *point, const char *variable = "rh") {
  JsonDocument d; auto c = d["controllers"].to<JsonArray>().add<JsonObject>();
  c["id"] = "env"; c["variable"] = variable; c["band"] = 1;
  c["source"]["op"] = "single"; c["source"]["points"].to<JsonArray>().add(point);
  return dump(d);
}
std::string rule(const char *key = "p/rh", const char *kind = "notify", const char *output = "") {
  JsonDocument d; auto r = d["rules"].to<JsonArray>().add<JsonObject>();
  r["id"] = "r"; r["enabled"] = false;
  r["when"]["kind"] = "sensor"; r["when"]["key"] = key;
  r["when"]["compare"] = "above"; r["when"]["value"] = 10;
  auto a = r["do"].to<JsonArray>().add<JsonObject>(); a["kind"] = kind;
  a["text"] = "test"; a["output"] = output; a["on"] = true;
  a["percent"] = 50; a["mode"] = "cool"; a["temp"] = 24;
  return dump(d);
}
void unchanged(Master &m, ConfigStore &s, const char *path, const std::string &payload) {
  const auto before = api(m, "GET", path).body; const auto saved = s.data; const auto writes = s.writes;
  // Guardar valida sólo reglas activas: lo rechazable se prueba con ellas activadas.
  auto doc = parse(payload);
  if (doc["rules"].is<JsonArray>()) for (JsonObject r : doc["rules"].as<JsonArray>()) r["enabled"] = true;
  CHECK_EQ(api(m, "POST", path, dump(doc)).status, 400);
  CHECK_EQ(api(m, "GET", path).body, before); CHECK(s.data == saved); CHECK_EQ(s.writes, writes);
}
}

TEST_CASE("ambiente: lux no sirve para humedad y lote rechazado no muta") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "controllers", controller("p")).status, 200);
  unchanged(m, s, "controllers", controller("lux"));
  auto disabled = parse(controller("lux")); disabled["controllers"][0]["enabled"] = false;
  unchanged(m, s, "controllers", dump(disabled));
  unchanged(m, s, "controllers", controller("ausente"));
  CHECK_EQ(api(m, "POST", "controllers", controller("lux", "lux")).status, 200);
}
TEST_CASE("ambiente: fuente ya guardada que dejo de publicar se conserva; nueva o cambiada no") {
  ConfigStore s; s.data["controllers"] = controller("fantasma");
  Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "controllers", controller("fantasma")).status, 200);
  CHECK(api(m, "GET", "controllers").body.find("fantasma") != std::string::npos);
  auto added = parse(controller("fantasma"));
  added["controllers"][0]["source"]["points"].add("lux");
  unchanged(m, s, "controllers", dump(added));
  unchanged(m, s, "controllers", controller("fantasma", "temp"));
  auto neu = parse(controller("fantasma")); neu["controllers"][0]["id"] = "otro";
  unchanged(m, s, "controllers", dump(neu));
}
TEST_CASE("ambiente: VPD requiere temperatura y humedad sin exigir lectura") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "controllers", controller("p", "vpd")).status, 200);
  auto links = parse(api(m, "GET", "devices").body);
  auto req = links["devices"][0].as<JsonObject>(); req["links"].as<JsonArray>().remove(1);
  JsonDocument payload; payload.set(req);
  CHECK_EQ(api(m, "POST", "devices/confirm", dump(payload)).status, 200);
  CHECK_EQ(api(m, "POST", "controllers", controller("p", "vpd")).status, 200);
  auto neu = parse(controller("p", "vpd")); neu["controllers"][0]["id"] = "otro";
  unchanged(m, s, "controllers", dump(neu));
}
TEST_CASE("ambiente: virtuales y respaldo validan por magnitud configurada") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "virtuals", R"({"virtuals":[{"id":"v","op":"first","points":["lux","p"]}]})").status, 200);
  CHECK_EQ(api(m, "POST", "controllers", controller("v", "rh")).status, 200);
  CHECK_EQ(api(m, "POST", "controllers", controller("v", "vpd")).status, 200);
  unchanged(m, s, "controllers", controller("v", "co2"));
}
TEST_CASE("reglas: sensor de disparador y condicion ausentes rechazan lote entero") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "rules", rule()).status, 200);
  unchanged(m, s, "rules", rule("ausente/lux"));
  auto d = parse(rule()); auto c = d["rules"][0]["if"].to<JsonArray>().add<JsonObject>();
  c["kind"] = "sensor"; c["key"] = "ausente/rh"; c["compare"] = "above"; c["value"] = 60;
  unchanged(m, s, "rules", dump(d));
  auto batch = parse(rule()); batch["rules"].as<JsonArray>().add(d["rules"][0]); batch["rules"][1]["id"] = "rota";
  unchanged(m, s, "rules", dump(batch));
}
TEST_CASE("reglas: RSSI duty y VPD existen sin lecturas actuales") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  for (const char *key : {"node/rssi", "out/dim_duty", "p/vpd"}) {
    CHECK_EQ(api(m, "POST", "rules", rule(key)).status, 200);
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":true})").status, 200);
  }
}
TEST_CASE("reglas: DIM e IR rechazan capacidad incompatible sin mutar") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "rules", rule()).status, 200);
  for (const char *key : {"out/switch", "out/fixed", "out/ir", "no/output"})
    unchanged(m, s, "rules", rule("p/rh", "dim", key));
  for (const char *key : {"out/switch", "out/dim", "no/output"})
    unchanged(m, s, "rules", rule("p/rh", "ir", key));
  CHECK_EQ(api(m, "POST", "rules", rule("p/rh", "dim", "out/dim")).status, 200);
  CHECK_EQ(api(m, "POST", "rules", rule("p/rh", "ir", "out/ir")).status, 200);
}
TEST_CASE("reglas: habilitar heredada invalida falla sin mutar y deshabilitar siempre funciona") {
  for (const char *body : {
    R"({"rules":[{"id":"r","enabled":false,"when":{"kind":"sensor","key":"missing/rh","compare":"above","value":60},"do":[{"kind":"notify","text":"x"}]}]})",
    R"({"rules":[{"id":"r","enabled":false,"when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"missing/out","on":true}]}]})",
    R"({"rules":[{"id":"r","enabled":false,"when":{"kind":"every","minutes":1},"do":[{"kind":"target","controller":"missing","day":22}]}]})"}) {
    ConfigStore s; s.data["rules"] = body;
    auto inherited = parse(s.data["rules"]); inherited["rules"][0]["enabled"] = true;
    s.data["rules"] = dump(inherited); Master m(&s, nullptr, nullptr); m.begin();
    api(m, "GET", "rules"); const auto saved = s.data; const auto before = api(m, "GET", "rules").body; auto writes = s.writes;
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":true})").status, 400);
    CHECK_EQ(api(m, "GET", "rules").body, before); CHECK(s.data == saved); CHECK_EQ(s.writes, writes);
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":false})").status, 200);
  }
}
TEST_CASE("reglas: habilitacion revalida DIM e IR tras cambiar entidad") {
  for (const char *kind : {"dim", "ir"}) {
    ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
    const char *out = std::string(kind) == "dim" ? "out/dim" : "out/ir";
    CHECK_EQ(api(m, "POST", "rules", rule("p/rh", kind, out)).status, 200);
    auto *d = m.registry().find("node");
    for (auto &l : d->links) if (l.key == out) l.entity = "switch/Otra";
    const auto before = api(m, "GET", "rules").body; const auto saved = s.data;
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":true})").status, 400);
    CHECK_EQ(api(m, "GET", "rules").body, before); CHECK(s.data == saved);
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":false})").status, 200);
  }
}
TEST_CASE("reglas: habilitar valida solo regla elegida y su cadena de habilitaciones") {
  ConfigStore s; s.data["rules"] = R"({"rules":[
    {"id":"ok","enabled":false,"when":{"kind":"every","minutes":1},"do":[{"kind":"notify","text":"x"}]},
    {"id":"bad","enabled":false,"when":{"kind":"sensor","key":"missing/rh","compare":"above","value":60},"do":[{"kind":"notify","text":"x"}]},
    {"id":"caller","enabled":false,"when":{"kind":"every","minutes":1},"do":[{"kind":"rule","rule":"bad","on":true}]},
    {"id":"stop","enabled":false,"when":{"kind":"every","minutes":1},"do":[{"kind":"rule","rule":"bad","on":false}]}]})";
  Master m(&s, nullptr, nullptr); m.begin();
  CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"ok","on":true})").status, 200);
  const auto before = api(m, "GET", "rules").body; const auto saved = s.data;
  CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"caller","on":true})").status, 400);
  CHECK_EQ(api(m, "GET", "rules").body, before); CHECK(s.data == saved);
  CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"stop","on":true})").status, 200);
}
TEST_CASE("riego: bomba y zonas 1 4 5 8 se rechazan al guardar y habilitar") {
  for (const char *role : {"bomba", "zona1", "zona4", "zona5", "zona8"}) {
    ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
    CHECK_EQ(api(m, "POST", "rules", rule("p/rh", "switch", "out/switch")).status, 200);
    auto *d = m.registry().find("node"); for (auto &l : d->links) if (l.key == "out/switch") l.role = role;
    unchanged(m, s, "rules", rule("p/rh", "switch", "out/switch"));
    const auto before = api(m, "GET", "rules").body; const auto saved = s.data;
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":true})").status, 400);
    CHECK_EQ(api(m, "GET", "rules").body, before); CHECK(s.data == saved);
    CHECK_EQ(api(m, "POST", "rules/enable", R"({"id":"r","on":false})").status, 200);
  }
}
TEST_CASE("equipos: roles numericos exigen magnitud y binarios exigen tipo") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  for (const char *payload : {
    R"({"id":"node","links":[{"entity":"sensor/T","key":"p/temp","role":"bomba"}]})",
    R"({"id":"node","links":[{"entity":"sensor/Lux","key":"lux/lux","role":"flujo"}]})",
    R"({"id":"node","links":[{"entity":"sensor/T","key":"p/temp","role":"luz_sensor"}]})",
    R"({"id":"node","links":[{"entity":"sensor/WiFi","key":"node/rssi","role":"luz_sensor"}]})",
    R"({"id":"node","links":[{"entity":"sensor/5 V","key":"node/rail","role":"flujo"}]})",
    R"({"id":"node","links":[{"entity":"sensor/T","key":"p/temp","role":"puerta"}]})",
    R"({"id":"node","links":[{"entity":"binary_sensor/Puerta","key":"node/door","role":"luz_sensor"}]})",
    R"({"id":"node","links":[{"entity":"switch/Salida","key":"out/switch","role":"puerta"}]})"}) {
    const auto before = api(m, "GET", "devices").body; const auto saved = s.data; const auto writes = s.writes;
    CHECK_EQ(api(m, "POST", "devices/confirm", payload).status, 400);
    CHECK_EQ(api(m, "GET", "devices").body, before); CHECK(s.data == saved); CHECK_EQ(s.writes, writes);
  }
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"sensor/Lux","key":"lux/lux","role":"luz_sensor"},{"entity":"binary_sensor/Puerta","key":"node/door","role":"puerta"}]})").status, 200);
}
TEST_CASE("equipos: correcciones heredadas y referencias sobreviven renombre y se quitan explicitamente") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  CHECK_EQ(api(m, "POST", "rules", rule("node/rssi")).status, 200);
  auto *dev = m.registry().find("node");
  for (auto &l : dev->links) if (l.key == "node/rssi") l.offset = 7;
  auto req = parse(R"({"id":"node","new_id":"renamed","label":"Mi equipo","links":[{"entity":"sensor/WiFi","key":"custom/rssi","label":"Mi señal"}]})");
  CHECK_EQ(api(m, "POST", "devices/confirm", dump(req)).status, 200);
  auto result = parse(api(m, "GET", "devices").body);
  CHECK_EQ(result["devices"][0]["links"][0]["offset"].as<float>(), 7.0f);
  CHECK(api(m, "GET", "rules").body.find("custom/rssi") != std::string::npos);
  req["id"] = "renamed"; req.remove("new_id"); req["links"][0]["offset"] = 0;
  CHECK_EQ(api(m, "POST", "devices/confirm", dump(req)).status, 200);
  CHECK_EQ(m.registry().find("renamed")->links[0].offset, 0.0f);
}

TEST_CASE("reglas: motor no habilita una regla marcada invalida y siempre permite apagarla") {
  Room room(nullptr, nullptr, nullptr); RoomConfig cfg;
  Rule caller; caller.id = "caller"; caller.trigger.kind = TriggerKind::INTERVAL; caller.trigger.every_ms = 60000;
  Action enable; enable.kind = ActionKind::ENABLE_RULE; enable.rule = "bad"; enable.on = true;
  caller.actions.push_back(enable);
  Rule bad; bad.id = "bad"; bad.enabled = false;
  bad.trigger.kind = TriggerKind::SENSOR; bad.trigger.key = "missing/rh";
  cfg.rules = {caller, bad}; cfg.unavailable_rules.insert("bad"); room.configure(cfg);
  room.tick(cptest::at(10, 0), 0); room.tick(cptest::at(10, 1), 60000);
  CHECK(!room.rules().find("bad")->enabled);
  cfg.rules[0].actions[0].on = false; cfg.rules[1].enabled = true; room.configure(cfg);
  room.tick(cptest::at(10, 2), 120000);
  CHECK(!room.rules().find("bad")->enabled);
}
TEST_CASE("equipos: roles heredados incompatibles requieren reparar sin perder correcciones") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  for (auto &l : m.registry().find("node")->links) if (l.key == "node/rail") { l.role = "luz_sensor"; l.offset = 0.4f; }
  const auto before = api(m, "GET", "devices").body; const auto saved = s.data;
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"sensor/5 V","key":"node/rail","role":"luz_sensor"}]})").status, 400);
  CHECK_EQ(api(m, "GET", "devices").body, before); CHECK(s.data == saved);
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"sensor/5 V","key":"node/rail","role":""}]})").status, 200);
  CHECK_EQ(m.registry().find("node")->links[0].offset, 0.4f);
}
TEST_CASE("equipos: unidades de medicion y diagnostico mandan sobre rotulo y clave") {
  ConfigStore s; Master m(&s, nullptr, nullptr); m.begin(); equipment(m);
  m.registry().saw_entity("node", "sensor/WiFi", "dBm");
  m.registry().saw_entity("node", "sensor/5 V", "V");
  m.registry().saw_entity("node", "sensor/Lux", "lx");
  for (const char *entity : {"sensor/WiFi", "sensor/5 V"}) {
    JsonDocument req; req["id"] = "node"; auto l = req["links"].to<JsonArray>().add<JsonObject>();
    l["entity"] = entity; l["key"] = "fake/lux"; l["role"] = "luz_sensor";
    const auto before = api(m, "GET", "devices").body; const auto saved = s.data;
    CHECK_EQ(api(m, "POST", "devices/confirm", dump(req)).status, 400);
    CHECK_EQ(api(m, "GET", "devices").body, before); CHECK(s.data == saved);
  }
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"node","links":[{"entity":"sensor/Lux","key":"custom/light","role":"luz_sensor"},{"entity":"binary_sensor/Flujo","key":"node/flow","role":"flujo"},{"entity":"binary_sensor/Falla","key":"node/fault","role":"falla"}]})").status, 200);
}
