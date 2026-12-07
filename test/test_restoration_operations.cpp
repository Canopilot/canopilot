// Contratos de restauración completa y persistencia posterior. Store sólo guarda blobs.
#include <functional>
#include <map>
#include <ArduinoJson.h>
#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master_internal.h"

using namespace cp;
namespace {
struct RestoreStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::vector<std::string> writes;
  size_t fail_at{0};
  std::function<void()> saving;
  bool load(const std::string &key, std::string &value) override {
    auto it = data.find(key); if (it == data.end()) return false; value = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    writes.push_back(key); if (saving) saving();
    if (fail_at == writes.size()) return false;
    data[key] = value; return true;
  }
};
JsonDocument parse(const std::string &text) { JsonDocument d; CHECK(!deserializeJson(d, text)); return d; }
std::string encode(JsonVariantConst d) { std::string s; serializeJson(d, s); return s; }
ApiResponse post(Master &m, const char *path, const std::string &body) {
  return m.api("POST", std::string("/cp/api/") + path, "", body, {}, 1000);
}
std::string get(Master &m, const char *path) {
  return m.api("GET", std::string("/cp/api/") + path, "", "", {}, 1000).body;
}
void seed(Master &m) {
  CHECK_EQ(post(m, "devices/add", R"({"id":"nuevo","driver":"esphome","host":"192.0.2.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"nuevo","label":"Igual","links":[{"entity":"sensor/T","key":"a/temp","label":"Igual"},{"entity":"sensor/H","key":"a/rh","label":"Igual"},{"entity":"switch/S","key":"nuevo/out","role":"extractor","label":"Igual","apagar_sin_dueno":false}]})").status, 200);
  CHECK_EQ(post(m, "virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["a"]},{"id":"top","op":"max","points":["v"]}]})").status, 200);
  CHECK_EQ(post(m, "controllers", R"({"controllers":[{"id":"c","variable":"temp","source":{"op":"single","points":["top"]},"targets":[{"phase":"vege","day":24,"night":20}],"band":2,"outputs":[{"role":"extractor","direction":"lowers"}]}]})").status, 200);
  CHECK_EQ(post(m, "rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"a/temp","compare":"above","value":30},"do":[{"kind":"switch","output":"nuevo/out","on":false},{"kind":"target","controller":"c","day":23}]}]})").status, 200);
}
std::string backup() { RestoreStore s; Master m(&s, nullptr, nullptr); m.begin(); seed(m); return get(m, "backup"); }
void old_runtime(Master &m) {
  CHECK_EQ(post(m, "devices/add", R"({"id":"viejo","driver":"esphome","host":"192.0.2.9"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"viejo","links":[{"entity":"switch/S","key":"viejo/out","role":"extractor"}]})").status, 200);
  m.take_outbox(); m.room().on_sensor("previo/temp", 31, 1000);
}
}

TEST_CASE("restore: respaldo anterior a B sin rotulos reemplaza campos en vez de mezclarlos") {
  auto legacy = parse(backup());
  auto cfg = legacy["config"].as<JsonObject>();
  const JsonArray devices = cfg["devices"]["devices"].as<JsonArray>();
  for (JsonObject d : devices) {
    d.remove("label"); const JsonArray links = d["links"].as<JsonArray>();
    for (JsonObject l : links) l.remove("label");
  }
  cfg["room"].remove("point_names"); cfg["room"].remove("point_slots"); cfg["room"].remove("leaf_offset");
  cfg.remove("tasks"); cfg.remove("shortcuts");
  const auto body = encode(legacy.as<JsonVariantConst>());
  RestoreStore s; Master m(&s, nullptr, nullptr); m.begin();
  auto room = parse(get(m, "room")); room["point_names"]["a"] = "Vigente"; room["prime_s"][0] = 17;
  CHECK_EQ(post(m, "room", encode(room.as<JsonVariantConst>())).status, 200);
  CHECK_EQ(post(m, "settings", R"({"telegram_chat":"actual"})").status, 200);
  s.writes.clear(); CHECK_EQ(post(m, "backup", body).status, 200);
  // Después de la config, una sola escritura: restaurar guarda la revisión pendiente en «views», fuera del respaldo.
  CHECK(s.writes == std::vector<std::string>({"config", "views"})); CHECK_EQ(s.data.at("config"), body);
  CHECK(m.registry().find("nuevo")->label.empty()); CHECK(m.registry().find("nuevo")->links[0].label.empty());
  auto restored = parse(get(m, "backup"));
  CHECK_EQ(restored["config"]["room"]["point_names"].size(), 0U);
  CHECK_EQ(restored["config"]["room"]["prime_s"][0].as<int>(), 0);
  CHECK_EQ(m.settings().telegram_chat, "");
  CHECK_EQ(restored["config"]["tasks"]["tasks"].size(), 0U);
  CHECK_EQ(restored["config"]["shortcuts"]["shortcuts"].size(), 2U);
  Master reboot(&s, nullptr, nullptr); reboot.begin();
  CHECK_EQ(get(reboot, "backup"), get(m, "backup")); CHECK_EQ(s.data.at("config"), body);
}

TEST_CASE("restore: rotulos repetidos y referencias cruzadas sobreviven importacion y reinicio") {
  const auto body = backup(); RestoreStore s; Master m(&s, nullptr, nullptr); m.begin(); old_runtime(m);
  CHECK_EQ(post(m, "manual", R"({"output":"viejo/out","on":true,"minutes":5})").status, 200);
  m.room().tick({}, 1000);
  s.writes.clear();
  s.saving = [&]() { // Guardar la config ocurre con el registro y Room anteriores todavía vigentes.
    if (s.writes.back() != "config") return;  // «views» (la revisión pendiente) va después, con lo restaurado en RAM
    CHECK(m.registry().find("viejo") != nullptr); CHECK(m.registry().find("nuevo") == nullptr);
    float v = 0; CHECK(m.room().signals().get("previo/temp", 1000, v));
  };
  CHECK_EQ(post(m, "backup", body).status, 200); s.saving = {};
  CHECK(s.writes == std::vector<std::string>({"config", "views"}));
  CHECK(m.registry().find("viejo") == nullptr); CHECK_EQ(get(m, "backup"), body);
  float v = 0; CHECK(!m.room().signals().get("previo/temp", 1000, v));
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), 1U);
  if (!out.empty()) { CHECK_EQ(out[0].device, "viejo"); CHECK_EQ(out[0].host, "192.0.2.9"); CHECK(!out[0].command.on); CHECK_EQ(out[0].command.cause, "restaurar configuración"); }
  CHECK_EQ(m.registry().find("nuevo")->label, "Igual");
  CHECK_EQ(m.registry().find("nuevo")->links[0].key, "a/temp");
  CHECK(!m.registry().find("nuevo")->links[2].apagar_sin_dueno);
  Master reboot(&s, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "backup"), body);
}

TEST_CASE("restore: seccion invalida, referencias de reglas y version futura no producen efectos") {
  const auto body = backup();
  for (const char *problem : {"room", "rules", "namespace", "version", "masked", "shortcuts", "tasks"}) {
    auto invalid = parse(body);
    const std::string which = problem;
    if (which == "room") invalid["config"]["room"]["on_lux"] = -1;
    if (which == "rules") { auto a = invalid["config"]["rules"]["rules"][0]["do"].as<JsonArray>().add<JsonObject>(); a["kind"] = "rule"; a["rule"] = "ausente"; a["on"] = true; }
    if (which == "namespace") invalid["config"]["virtuals"]["virtuals"][0]["id"] = "nuevo";
    if (which == "version") invalid["version"] = 999;
    if (which == "masked") invalid["config"]["settings"]["mqtt_password"] = "***";
    if (which == "shortcuts" || which == "tasks") invalid["config"][problem] = false;
    RestoreStore s; Master m(&s, nullptr, nullptr); m.begin(); old_runtime(m);
    const auto before = get(m, "backup"); const auto disk = s.data;
    s.writes.clear(); CHECK_EQ(post(m, "backup", encode(invalid.as<JsonVariantConst>())).status, 400);
    CHECK(s.writes.empty()); CHECK(s.data == disk); CHECK_EQ(get(m, "backup"), before); CHECK(m.take_outbox().empty());
    float v = 0; CHECK(m.room().signals().get("previo/temp", 1000, v));
    Master reboot(&s, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "backup"), before);
  }
}

TEST_CASE("restore: fallo al guardar conserva RAM, pendientes y configuracion para reinicio") {
  const auto body = backup(); RestoreStore s; Master m(&s, nullptr, nullptr); m.begin(); old_runtime(m);
  CHECK_EQ(post(m, "manual", R"({"output":"viejo/out","on":true,"minutes":5})").status, 200);
  m.room().tick({}, 1000);
  const auto before = get(m, "backup"); const auto disk = s.data;
  s.writes.clear(); s.fail_at = 1;
  CHECK_EQ(post(m, "backup", body).status, 503);
  CHECK(s.writes == std::vector<std::string>({"config"})); CHECK(s.data == disk); CHECK_EQ(get(m, "backup"), before);
  CHECK(m.room().arbiter().has_claim("viejo/out", Owner::MANUAL));
  float v = 0; CHECK(m.room().signals().get("previo/temp", 1000, v));
  const auto queued = m.take_outbox(); CHECK(!queued.empty());
  for (const auto &r : queued) CHECK(r.command.cause != "restaurar configuración");
  Master reboot(&s, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "backup"), before);
}

TEST_CASE("restore: confirmacion fallida preserva el respaldo importado al reiniciar") {
  RestoreStore s; Master m(&s, nullptr, nullptr); m.begin(); CHECK_EQ(post(m, "backup", backup()).status, 200);
  const auto before = get(m, "backup");
  const auto disk = s.data;
  const char *request = R"({"id":"nuevo","new_id":"renombrado","label":"Rotulo","links":[{"entity":"sensor/T","key":"b/temp"},{"entity":"sensor/H","key":"b/rh"},{"entity":"switch/S","key":"renombrado/out","role":"extractor"}]})";
  s.writes.clear(); s.fail_at = 1;
  CHECK_EQ(post(m, "devices/confirm", request).status, 500);
  CHECK(s.writes == std::vector<std::string>{"config"}); CHECK(s.data == disk);
  CHECK_EQ(get(m, "backup"), before);
  Master previous(&s, nullptr, nullptr); previous.begin(); CHECK_EQ(get(previous, "backup"), before);

  s.writes.clear(); s.fail_at = 0;
  CHECK_EQ(post(m, "devices/confirm", request).status, 200);
  CHECK(s.writes == std::vector<std::string>{"config"});
  const auto after = get(m, "backup");
  Master reboot(&s, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "backup"), after);
  CHECK_EQ(parse(get(reboot, "rules"))["rules"][0]["when"]["key"].as<std::string>(), "b/temp");
  CHECK_EQ(parse(get(reboot, "virtuals"))["virtuals"][0]["points"][0].as<std::string>(), "b");
}

TEST_CASE("restore policy: candidato es independiente y un error no lo modifica") {
  cp::detail::PreparedRestore out;
  { auto d = parse(backup()); CHECK_EQ(cp::detail::prepare_restore(d.as<JsonObjectConst>(), out).status, 200); }
  CHECK_EQ(out.devices[0].label, "Igual"); CHECK_EQ(out.virtuals[1].source.points[0], "v");
  auto invalid = parse(backup()); invalid["config"]["settings"]["mqtt_password"] = "***";
  CHECK_EQ(cp::detail::prepare_restore(invalid.as<JsonObjectConst>(), out).status, 400);
  CHECK_EQ(out.devices[0].label, "Igual"); CHECK_EQ(out.rules[0].actions[0].output, "nuevo/out");
}

TEST_CASE("restore policy: no hereda validacion de referencias externas del POST ordinario") {
  auto d = parse(backup());
  d["config"]["rules"]["rules"][0]["do"][0]["output"] = "ausente/out";
  d["config"]["rules"]["rules"][0]["do"][1]["controller"] = "ausente";
  RestoreStore s; Master m(&s, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, "backup", encode(d.as<JsonVariantConst>())).status, 200);
  CHECK_EQ(post(m, "rules", encode(d["config"]["rules"])).status, 400);
  Master reboot(&s, nullptr, nullptr); reboot.begin();
  bool warned = false; for (const auto &error : reboot.config_errors()) warned = warned || error.find("ausente") != std::string::npos;
  CHECK(warned);
  CHECK_EQ(get(reboot, "rules"), get(m, "rules"));
}
