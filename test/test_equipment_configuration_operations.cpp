// Contrato HTTP y persistencia parcial de equipos/virtuales, por sección y bundle.
#include <ArduinoJson.h>
#include <map>
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "renames.h"
using namespace cp;
namespace {
struct RecordingStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::vector<std::string> writes;
  size_t fail_at{0}; bool fail_all{false};
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    writes.push_back(key); if (fail_all || fail_at == writes.size()) return false; data[key] = value; return true;
  }
};
JsonDocument parse(const std::string &s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
ApiResponse post(Master &m, const char *path, const std::string &body) {
  return m.api("POST", std::string("/cp/api/") + path, "", body, {}, 1000);
}
std::string get(Master &m, const char *path) {
  return m.api("GET", std::string("/cp/api/") + path, "", "", {}, 1000).body;
}
std::string links(const char *a, const char *b, const char *out) {
  return std::string(R"([{"entity":"sensor/T1","key":")") + a + R"(/temp"},{"entity":"sensor/H1","key":")" + a +
    R"(/rh"},{"entity":"sensor/T2","key":")" + b + R"(/temp"},{"entity":"sensor/H2","key":")" + b +
    R"(/rh"},{"entity":"switch/S","role":"extractor","key":")" + out + R"("}])";
}
void seed(Master &m, RecordingStore &s, bool bundle) {
  CHECK_EQ(post(m, "devices/add", R"({"id":"equipo","driver":"esphome","host":"192.0.2.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", std::string(R"({"id":"equipo","links":)") + links("a", "b", "equipo/out") + "}").status, 200);
  CHECK_EQ(post(m, "point-slots", "{}").status, 200);
  CHECK_EQ(post(m, "virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["a"]},{"id":"top","op":"max","points":["v"]}]})").status, 200);
  CHECK_EQ(post(m, "controllers", R"({"controllers":[{"id":"c","variable":"temp","source":{"op":"single","points":["a"]},"targets":[{"phase":"vege","day":24,"night":20}],"band":2,"outputs":[{"role":"extractor","direction":"lowers"}]}]})").status, 200);
  CHECK_EQ(post(m, "rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"a/temp","compare":"above","value":30},"do":[{"kind":"switch","output":"equipo/out","on":false}]}]})").status, 200);
  if (bundle) s.data["config"] = get(m, "backup");
  s.writes.clear(); m.take_outbox();
}
}
TEST_CASE("L1 confirmar: rol valido, rechazo y reintento conservan el contrato HTTP") {
  RecordingStore s;
  Master m(&s, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, "devices/add", R"({"id":"equipo","driver":"esphome","host":"192.0.2.1"})").status, 200);
  m.take_outbox();
  const auto before = get(m, "devices");
  const auto disk = s.data;
  const char *valid = R"({"id":"equipo","links":[{"entity":"switch/S","key":"equipo/out","role":"ventilador"}]})";
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"equipo","kind":"potencia","links":[{"entity":"switch/S","key":"equipo/out","role":"zona1"}]})").status, 400);
  CHECK_EQ(get(m, "devices"), before);
  CHECK(s.data == disk && s.writes.empty() && m.take_outbox().empty());
  s.fail_at = 1;
  CHECK_EQ(post(m, "devices/confirm", valid).status, 500);
  CHECK_EQ(get(m, "devices"), before);
  CHECK(s.data == disk && m.take_outbox().empty());
  CHECK_EQ(post(m, "devices/confirm", valid).body, "{\"ok\":true}");
  CHECK_EQ(post(m, "devices/confirm", valid).body, "{\"ok\":true}");
  Master reboot(&s, nullptr, nullptr); reboot.begin();
  CHECK_EQ(parse(get(reboot, "devices"))["devices"][0]["links"][0]["role"].as<std::string>(), "ventilador");
}
TEST_CASE("L1 confirmar: migracion guarda una unidad y un corte deja disco, motor y cola anteriores") {
  for (bool bundle : {false, true}) for (bool fail : {false, true}) {
    RecordingStore s;
    { Master initial(&s, nullptr, nullptr); initial.begin(); seed(initial, s, bundle); }
    Master m(&s, nullptr, nullptr); m.begin(); s.writes.clear(); m.take_outbox();
    const auto old = s.data;
    const auto before = get(m, "backup");
    const std::string request = std::string(R"({"id":"equipo","new_id":"nuevo","label":"Rotulo","links":)") +
                                links("c", "d", "nuevo/out") + "}";
    if (fail) {
      s.fail_at = 1;
      CHECK_EQ(post(m, "devices/confirm", request).status, 500);
      CHECK_EQ(s.writes.size(), 1U);
      CHECK(s.data == old);
      CHECK_EQ(get(m, "backup"), before);
      CHECK(m.take_outbox().empty());
      Master reboot(&s, nullptr, nullptr); reboot.begin();
      CHECK_EQ(get(reboot, "backup"), before);
      s.fail_at = 0; s.writes.clear();
    }
    CHECK_EQ(post(m, "devices/confirm", request).status, 200);
    CHECK(s.writes == std::vector<std::string>{"config"});
    CHECK(m.registry().find("equipo") == nullptr);
    Master reboot(&s, nullptr, nullptr); reboot.begin();
    const auto *device = reboot.registry().find("nuevo");
    CHECK(device != nullptr);
    if (device) {
      CHECK_EQ(device->label, "Rotulo");
      CHECK_EQ(device->links.back().role, "extractor");
    }
    CHECK_EQ(parse(get(reboot, "room"))["point_slots"]["a"]["device"].as<std::string>(), "nuevo");
    CHECK_EQ(parse(get(reboot, "rules"))["rules"][0]["when"]["key"].as<std::string>(), "c/temp");
    CHECK_EQ(parse(get(reboot, "controllers"))["controllers"][0]["source"]["points"][0].as<std::string>(), "c");
    CHECK_EQ(parse(get(reboot, "virtuals"))["virtuals"][0]["points"][0].as<std::string>(), "c");
  }
}
TEST_CASE("equipment config operations: renombre de virtual encadenado conserva guardados parciales") {
  const std::vector<std::string> sections = {"rules", "controllers", "virtuals"};
  for (bool bundle : {false, true}) for (size_t fail = 0; fail <= sections.size(); ++fail) {
    RecordingStore s; Master initial(&s, nullptr, nullptr); initial.begin(); seed(initial, s, false);
    CHECK_EQ(post(initial, "controllers", R"({"controllers":[{"id":"c","variable":"temp","source":{"op":"single","points":["v"]},"targets":[{"phase":"vege","day":24,"night":20}],"band":2,"outputs":[{"role":"extractor","direction":"lowers"}]}]})").status, 200);
    CHECK_EQ(post(initial, "rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"v/temp","compare":"above","value":30},"do":[{"kind":"switch","output":"equipo/out","on":false}]}]})").status, 200);
    if (bundle) s.data["config"] = get(initial, "backup");
    Master m(&s, nullptr, nullptr); m.begin();
    auto before = s.data; s.writes.clear(); s.fail_at = fail;
    auto response = post(m, "virtuals", R"({"virtuals":[{"id":"nuevo","op":"average","points":["a"]},{"id":"top","op":"max","points":["v"]}],"renames":{"v":"nuevo"}})");
    CHECK_EQ(response.status, fail ? 500 : 200);
    if (fail) CHECK_EQ(parse(response.body)["error"].as<std::string>(), "Aplicado, pero no se pudo guardar " + sections[fail - 1] + ": rige hasta que el master reinicie");
    CHECK_EQ(s.writes.size(), sections.size());
    for (size_t i = 0; i < sections.size(); ++i) CHECK_EQ(s.writes[i], bundle ? "config" : sections[i]);
    CHECK_EQ(parse(get(m, "virtuals"))["virtuals"][1]["points"][0].as<std::string>(), "nuevo");
    CHECK_EQ(parse(get(m, "rules"))["rules"][0]["when"]["key"].as<std::string>(), "nuevo/temp");
    CHECK_EQ(parse(get(m, "controllers"))["controllers"][0]["source"]["points"][0].as<std::string>(), "nuevo");
    if (!bundle) for (size_t i = 0; i < sections.size(); ++i) CHECK_EQ(s.data[sections[i]] == before.at(sections[i]), fail == i + 1);
    Master reboot(&s, nullptr, nullptr); reboot.begin();
    // Bundle: un guardado posterior incluye el estado vigente de todas las secciones.
    const bool old_virtual = !bundle && fail == 3;
    CHECK_EQ(parse(get(reboot, "virtuals"))["virtuals"][0]["id"].as<std::string>(), old_virtual ? "v" : "nuevo");
    CHECK_EQ(parse(get(reboot, "rules"))["rules"][0]["when"]["key"].as<std::string>(), !bundle && fail == 1 ? "v/temp" : "nuevo/temp");
  }
}
TEST_CASE("equipment config operations: rotulos repetidos y alta repetida no cambian identidades ni referencias") {
  RecordingStore s; Master m(&s, nullptr, nullptr); m.begin(); seed(m, s, false);
  const auto rules = get(m, "rules"), controllers = get(m, "controllers"), virtuals = get(m, "virtuals"), room = get(m, "room");
  const auto devices = get(m, "devices");
  CHECK_EQ(post(m, "devices/add", R"({"id":"equipo","driver":"esphome","host":"192.0.2.1"})").status, 400);
  CHECK_EQ(get(m, "devices"), devices); CHECK(s.writes.empty()); CHECK(m.take_outbox().empty());
  auto req = parse(std::string(R"({"id":"equipo","label":"Igual","links":)") + links("a", "b", "equipo/out") + "}");
  for (JsonObject link : req["links"].as<JsonArray>()) link["label"] = "Igual";
  std::string body; serializeJson(req, body); CHECK_EQ(post(m, "devices/confirm", body).status, 200);
  CHECK_EQ(m.registry().find("equipo")->label, "Igual");
  CHECK_EQ(get(m, "rules"), rules); CHECK_EQ(get(m, "controllers"), controllers); CHECK_EQ(get(m, "virtuals"), virtuals); CHECK_EQ(get(m, "room"), room);
  CHECK(s.writes == std::vector<std::string>({"devices"}));
  CHECK_EQ(post(m, "devices/add", R"({"id":"segundo","driver":"esphome","host":"192.0.2.2"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"segundo","label":"Igual","links":[{"entity":"sensor/T","key":"segundo/temp","label":"Igual"}]})").status, 200);
  CHECK_EQ(m.registry().find("equipo")->label, m.registry().find("segundo")->label);
  CHECK_EQ(m.registry().find("segundo")->links[0].key, "segundo/temp");
}
TEST_CASE("equipment config operations: nombres y slots revierten RAM cuando no se guarda room") {
  for (bool bundle : {false, true}) {
    RecordingStore s;
    { Master initial(&s, nullptr, nullptr); initial.begin(); seed(initial, s, bundle); }
    Master m(&s, nullptr, nullptr); m.begin(); s.writes.clear();
    CHECK_EQ(post(m, "point-name", R"({"point":"a","name":"Igual"})").status, 200);
    CHECK_EQ(post(m, "point-name", R"({"point":"b","name":"Igual"})").status, 200);
    auto before = get(m, "room"); s.writes.clear(); s.fail_all = true;
    CHECK_EQ(post(m, "point-name", R"({"point":"a","name":"Cambio"})").status, 500);
    CHECK_EQ(get(m, "room"), before);
    CHECK_EQ(post(m, "point-name", R"({"point":"a","name":"   "})").status, 500);
    CHECK_EQ(get(m, "room"), before);
    Master reboot(&s, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "room"), before);
    s.fail_all = false;
    auto room = parse(get(m, "room")); room["point_slots"].to<JsonObject>();
    std::string body; serializeJson(room, body);
    CHECK_EQ(post(m, "room", body).status, 200);
    before = get(m, "room"); s.writes.clear(); s.fail_all = true;
    CHECK_EQ(post(m, "point-slots", "{}").status, 500); CHECK_EQ(get(m, "room"), before);
    CHECK_EQ(s.writes.size(), 1U); if (!s.writes.empty()) CHECK_EQ(s.writes[0], bundle ? "config" : "room");
  }
}

TEST_CASE("repuesto en misma direccion tras reinicio traslada solo si se pide") {
  for (bool transfer : {false, true}) {
    RecordingStore s;
    { Master old(&s, nullptr, nullptr); old.begin(); seed(old, s, false);
      CHECK_EQ(post(old, "devices/remove", R"({"id":"equipo"})").status, 200); }
    Master m(&s, nullptr, nullptr); m.begin();
    CHECK_EQ(post(m, "devices/add", R"({"id":"repuesto","driver":"esphome","host":"192.0.2.1"})").status, 200);
    auto devices = parse(get(m, "devices"));
    CHECK_EQ(devices["devices"][0]["replace_references"][0]["id"].as<std::string>(), "equipo");
    const std::string req = std::string(R"({"id":"repuesto","links":)") + R"([{"entity":"sensor/T1","key":"c/temp"},{"entity":"sensor/H1","key":"c/rh"},{"entity":"sensor/T2","key":"d/temp"},{"entity":"sensor/H2","key":"d/rh"}])" +
      (transfer ? R"(,"replace_references":"equipo"})" : "}");
    CHECK_EQ(post(m, "devices/confirm", req).status, 200);
    CHECK_EQ(parse(get(m, "rules"))["rules"][0]["when"]["key"].as<std::string>(), transfer ? "c/temp" : "a/temp");
    CHECK_EQ(parse(get(m, "controllers"))["controllers"][0]["source"]["points"][0].as<std::string>(), transfer ? "c" : "a");
    CHECK_EQ(parse(get(m, "virtuals"))["virtuals"][0]["points"][0].as<std::string>(), transfer ? "c" : "a");
  }
}
TEST_CASE("rechaza direccion diferente y entidades sin coincidencia antes de cambiar estado") {
  RecordingStore s; Master m(&s, nullptr, nullptr); m.begin(); seed(m, s, false);
  CHECK_EQ(post(m, "devices/remove", R"({"id":"equipo"})").status, 200);
  CHECK_EQ(post(m, "devices/add", R"({"id":"nuevo","driver":"esphome","host":"192.0.2.2"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"nuevo","replace_references":"equipo","links":[{"entity":"sensor/T1","key":"c/temp"}]})").status, 409);
  CHECK(m.registry().find("nuevo")->status == DeviceStatus::NEW);
  CHECK_EQ(post(m, "devices/remove", R"({"id":"nuevo"})").status, 200);
  CHECK_EQ(post(m, "devices/add", R"({"id":"nuevo","driver":"esphome","host":"192.0.2.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"nuevo","replace_references":"equipo","links":[{"entity":"sensor/otro","key":"c/temp"}]})").status, 409);
  CHECK(m.registry().find("nuevo")->status == DeviceStatus::NEW);
}

TEST_CASE("regla VPD sigue al punto solo si se mudo completo") {
  std::vector<EntityLink> before = {{"sensor/T", "a/temp", ""}, {"sensor/H", "a/rh", ""}};
  std::vector<EntityLink> after = {{"sensor/T", "b/temp", ""}, {"sensor/H", "b/rh", ""}};
  Rule rule; rule.trigger.key = "a/vpd";
  std::vector<Rule> rules{rule}; std::vector<ControllerConfig> controllers; std::vector<VirtualSensor> virtuals;
  apply_renames(plan_renames(before, after, {"b/temp", "b/rh"}), rules, controllers, virtuals);
  CHECK_EQ(rules[0].trigger.key, "b/vpd");
  rules[0].trigger.key = "a/vpd"; after.pop_back();
  apply_renames(plan_renames(before, after, {"b/temp"}), rules, controllers, virtuals);
  CHECK_EQ(rules[0].trigger.key, "a/vpd");
}
