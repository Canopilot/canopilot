#include <ArduinoJson.h>
#include <map>
#include <string>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "phase.h"

using namespace cp;

namespace {
struct ConfigStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  unsigned writes{0};
  bool fail_rules{false};
  bool fail_phases{false};
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    if (fail_rules && key == "rules") return false;
    if (fail_phases && (key == "phases" || key == "config")) return false;
    ++writes;
    data[key] = value;
    return true;
  }
};

ApiResponse api(Master &m, const char *method, const char *path, const std::string &body, const WallTime &wall, uint32_t ms) {
  return m.api(method, std::string("/cp/api/") + path, "", body, wall, ms);
}
ApiResponse api(Master &m, const char *method, const char *path, const std::string &body = "") {
  return api(m, method, path, body, cptest::at(10, 0), 1000);
}
std::string dump(const JsonDocument &doc) {
  std::string s;
  serializeJson(doc, s);
  return s;
}
JsonDocument parse(const std::string &s) {
  JsonDocument d;
  CHECK(!deserializeJson(d, s));
  return d;
}
JsonDocument state_of(Master &m, const WallTime &wall, uint32_t ms) {
  return parse(api(m, "GET", "state", "", wall, ms).body);
}
bool path_has(const std::vector<HttpRequest> &cmds, const char *fragment) {
  for (const auto &cmd : cmds)
    if (cmd.path.find(fragment) != std::string::npos) return true;
  return false;
}
std::vector<HttpRequest> take_cmds(Master &m) {
  std::vector<HttpRequest> out;
  for (auto &req : m.take_outbox())
    if (req.purpose == HttpRequest::Purpose::COMMAND) out.push_back(std::move(req));
  return out;
}
void equip(Master &m, bool dimmer = true, bool power = true, bool riego = false, bool lux = true) {
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", false, 1000);
  std::string links = R"([{"entity":"sensor/T","key":"p/temp"},{"entity":"sensor/CO2","key":"gas/co2"})";
  if (dimmer) links += R"(,{"entity":"light/Luces","key":"pot/luces","role":"luz"})";
  if (power) links += R"(,{"entity":"switch/Lamparas","key":"pot/lamparas"})";
  if (lux) links += R"(,{"entity":"sensor/Luz BH1750","key":"pot/bh1750_23/lux"})";
  if (riego) links += R"(,{"entity":"switch/Bomba","key":"pot/bomba","role":"bomba"},{"entity":"switch/Zona","key":"pot/zona","role":"zona1"})";
  links += "]";
  CHECK_EQ(api(m, "POST", "devices/confirm", std::string(R"({"id":"pot","links":)") + links + "}").status, 200);
}
void sse(Master &m, const std::string &json, uint32_t conn, const WallTime &wall, uint32_t ms) {
  m.on_esphome_event("pot", SseEvent{"state", json, ""}, wall, ms, conn);
}
std::string sw(const char *name, bool on, bool config = false) {
  std::string j = std::string("{\"id\":\"switch/") + name + "\",\"name\":\"" + name + "\",\"state\":\"" +
                  (on ? "ON" : "OFF") + "\",\"value\":" + (on ? "true" : "false");
  if (config) j += ",\"entity_category\":1";
  return j + "}";
}
void espera(Master &m, bool escalonar, double seconds, const WallTime &wall, uint32_t ms, uint32_t conn = 1) {
  sse(m, sw("Escalonar lámparas", escalonar, true), conn, wall, ms);
  if (seconds >= 0)
    sse(m, std::string("{\"id\":\"number/Espera entre lámparas\",\"name\":\"Espera entre lámparas\",\"state\":\"") +
               std::to_string(seconds) + "\",\"value\":" + std::to_string(seconds) + "}",
        conn, wall, ms);
}
JsonDocument phases_of(Master &m) { return parse(api(m, "GET", "phases").body); }
ApiResponse post_phases(Master &m, JsonDocument &doc) { return api(m, "POST", "phases", dump(doc)); }
void unchanged(Master &m, ConfigStore &s, JsonDocument &doc) {
  const auto before = api(m, "GET", "phases").body;
  const auto saved = s.data;
  const auto writes = s.writes;
  CHECK_EQ(post_phases(m, doc).status, 400);
  CHECK_EQ(api(m, "GET", "phases").body, before);
  CHECK(s.data == saved);
  CHECK_EQ(s.writes, writes);
}
std::string cause_of(JsonDocument &st, const char *key) {
  for (JsonObject o : st["outputs"].as<JsonArray>())
    if (o["key"] == key && !o["command"].isNull()) return std::string(o["command"]["cause"] | "");
  return "";
}
// La orden que el estado publica para una salida (`on`); -1 si la salida no está.
int on_of(JsonDocument &st, const char *key) {
  for (JsonObject o : st["outputs"].as<JsonArray>())
    if (o["key"] == key) return o["on"] == true ? 1 : 0;
  return -1;
}
}

TEST_CASE("nivel temporal: valida fase y nivel antes de guardar") {
  ConfigStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  equip(m, true, false);
  auto phases = phases_of(m);
  auto phase = phases["active"].as<std::string>();
  auto command = [&](const char *pct) {
    return api(m, "POST", "light/level", "{\"phase\":\"" + phase + "\",\"pct\":" + pct + "}");
  };
  auto state = [&] { return state_of(m, cptest::at(10, 0), 1000); };
  const auto saved = store.data;
  const auto writes = store.writes;
  CHECK_EQ(api(m, "POST", "light/level", R"({"phase":"otra","pct":40})").status, 409);
  CHECK_EQ(api(m, "POST", "light/level", "{\"phase\":\"" + phase + "\"}").status, 400);
  CHECK_EQ(command("0").status, 400);
  CHECK_EQ(command("40.5").status, 400);
  CHECK(store.data == saved);
  CHECK_EQ(store.writes, writes);
  CHECK_EQ(command("40").status, 200);
  CHECK_EQ(state()["light"]["phase_override_pct"].as<int>(), 40);
  CHECK_EQ(command("null").status, 200);
  CHECK(state()["light"]["phase_override_pct"].isNull());
  CHECK_EQ(store.writes, writes + 2);
}

TEST_CASE("nivel temporal: ponerlo y sacarlo deja un evento «nivel-temporal»; repetirlo, rechazarlo o no guardarlo, no") {
  ConfigStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  equip(m, true, false);
  const auto phase = phases_of(m)["active"].as<std::string>();
  const auto command = [&](const std::string &rest) {
    return api(m, "POST", "light/level", "{\"phase\":\"" + phase + "\"," + rest + "}").status;
  };
  CHECK_EQ(command(R"("pct":40,"actor":"ana")"), 200);
  CHECK_EQ(command(R"("pct":40)"), 200);
  CHECK_EQ(command(R"("pct":0)"), 400);
  store.fail_phases = true;
  CHECK_EQ(command(R"("pct":64)"), 500);
  store.fail_phases = false;
  CHECK_EQ(command(R"("pct":null)"), 200);
  std::vector<LogRecord> ev;
  for (const auto &rec : log.records)
    if (rec.kind == LogKind::EVENT && rec.id == "nivel-temporal") ev.push_back(rec);
  CHECK_EQ(ev.size(), 2U);
  if (ev.size() == 2) {
    CHECK_EQ(ev[0].cause, std::string("ana"));
    auto v = parse(ev[0].value);
    CHECK_EQ(v["phase"].as<std::string>(), phase);
    CHECK_EQ(v["pct"].as<int>(), 40);
    CHECK(v["before"].isNull());
    CHECK_EQ(ev[1].cause, std::string("web"));
    v = parse(ev[1].value);
    CHECK(v["pct"].isNull());
    CHECK_EQ(v["before"].as<int>(), 40);
  }
}

TEST_CASE("nivel temporal: reinicio conserva la fase; volver o cambiar de fase lo descarta") {
  for (const bool bundle : {false, true}) {
    ConfigStore store;
    Master m(&store, nullptr, nullptr);
    m.begin();
    equip(m, true, false);
    if (bundle)
      CHECK_EQ(api(m, "POST", "backup", api(m, "GET", "backup").body).status, 200);
    const auto phases = phases_of(m);
    const auto phase = phases["active"].as<std::string>();
    std::string other;
    for (JsonObjectConst row : phases["phases"].as<JsonArrayConst>())
      if (row["name"].as<std::string>() != phase) { other = row["name"].as<std::string>(); break; }
    CHECK(!other.empty());
    const auto set = [&](Master &master, const char *pct) {
      return api(master, "POST", "light/level", "{\"phase\":\"" + phase + "\",\"pct\":" + pct + "}");
    };
    const auto state = [&](Master &master) { return state_of(master, cptest::at(10, 0), 1000); };
    JsonDocument adjust;
    adjust["patch"] = true;
    auto row = adjust["phases"].to<JsonArray>().add<JsonObject>();
    row["name"] = phase;
    row["lights_on"] = "06:00";
    row["light_minutes"] = 1440;
    row["light_pct"] = 48;
    CHECK_EQ(post_phases(m, adjust).status, 200);
    CHECK_EQ(set(m, "38").status, 200);
    CHECK(parse(api(m, "GET", "backup").body)["config"]["phases"]["phase_override_pct"].isUnbound());
    CHECK(phases_of(m)["phase_override_pct"].isUnbound());

    Master restarted(&store, nullptr, nullptr);
    restarted.begin();
    CHECK_EQ(state(restarted)["phase"].as<std::string>(), phase);
    CHECK_EQ(state(restarted)["light"]["phase_override_pct"].as<int>(), 38);
    restarted.tick(cptest::at(10, 0), 2000);
    const auto lit = state_of(restarted, cptest::at(10, 0), 2000);
    CHECK_EQ(lit["light"]["phase_level_pct"].as<int>(), 48);
    CHECK_EQ(lit["light"]["level_pct"].as<int>(), 38);
    CHECK_EQ(lit["light"]["level_source"].as<std::string>(), "temporal");
    store.fail_phases = true;
    CHECK_EQ(set(restarted, "64").status, 500);
    CHECK_EQ(set(restarted, "null").status, 500);
    CHECK_EQ(state(restarted)["light"]["phase_override_pct"].as<int>(), 38);
    store.fail_phases = false;

    CHECK_EQ(set(restarted, "null").status, 200);
    Master cleared(&store, nullptr, nullptr);
    cleared.begin();
    CHECK(state(cleared)["light"]["phase_override_pct"].isNull());
    CHECK_EQ(set(cleared, "45").status, 200);
    CHECK_EQ(api(cleared, "POST", "phases/activate", "{\"name\":\"" + other + "\"}").status, 200);
    CHECK(state(cleared)["light"]["phase_override_pct"].isNull());
    CHECK_EQ(api(cleared, "POST", "phases/activate", "{\"name\":\"" + phase + "\"}").status, 200);
    Master returned(&store, nullptr, nullptr);
    returned.begin();
    CHECK_EQ(state(returned)["phase"].as<std::string>(), phase);
    CHECK(state(returned)["light"]["phase_override_pct"].isNull());
  }
}

TEST_CASE("nivel: 0 NaN y fuera de 1-100 no mutan; omitir conserva y null borra") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  CHECK(phases_of(m)["light_pct_notice"].is<const char *>());
  auto bad = phases_of(m);
  bad["phases"][0]["light_pct"] = 0;
  unchanged(m, s, bad);
  bad["phases"][0]["light_pct"] = 101;
  unchanged(m, s, bad);
  bad["phases"][0]["light_pct"] = 50.5;
  unchanged(m, s, bad);
  CHECK_EQ(api(m, "POST", "phases", R"({"phases":[{"light_pct":NaN}]})").status, 400);
  equip(m);
  auto ok = phases_of(m);
  ok["phases"][0]["light_pct"] = 1;
  CHECK_EQ(post_phases(m, ok).status, 200);
  CHECK_EQ(phases_of(m)["phases"][0]["light_pct"].as<int>(), 1);
  ok = phases_of(m);
  ok["phases"][0]["light_pct"] = 100;
  CHECK_EQ(post_phases(m, ok).status, 200);
  ok = phases_of(m);
  ok["phases"][0]["light_pct"] = 50.0;
  CHECK_EQ(post_phases(m, ok).status, 200);
  CHECK_EQ(phases_of(m)["phases"][0]["light_pct"].as<int>(), 50);
  ok = phases_of(m);
  ok["phases"][0].remove("light_pct");
  CHECK_EQ(post_phases(m, ok).status, 200);
  CHECK_EQ(phases_of(m)["phases"][0]["light_pct"].as<int>(), 50);
  ok = phases_of(m);
  ok["phases"][0]["light_pct"] = nullptr;
  CHECK_EQ(post_phases(m, ok).status, 200);
  CHECK(phases_of(m)["phases"][0]["light_pct"].isNull());
}

TEST_CASE("nivel: sin dimmer el mismo valor pasa, uno distinto no, y null si") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  auto same = phases_of(m);
  same["phases"][0]["light_pct"] = nullptr;
  CHECK_EQ(post_phases(m, same).status, 200);
  auto neu = phases_of(m);
  neu["phases"][0]["light_pct"] = 40;
  CHECK_EQ(post_phases(m, neu).status, 400);
  CHECK(phases_of(m)["phases"][0]["light_pct"].isNull());
  equip(m);
  neu = phases_of(m);
  neu["phases"][0]["light_pct"] = 40;
  CHECK_EQ(post_phases(m, neu).status, 200);
  CHECK(phases_of(m)["light_pct_notice"].isNull());
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = nullptr;
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  m.tick(cptest::at(10, 0), 2000);
  auto cmds = take_cmds(m);
  CHECK(path_has(cmds, "Luces"));
  CHECK(path_has(cmds, "brightness"));
  auto st = state_of(m, cptest::at(10, 0), 2000);
  CHECK_EQ(st["light"]["level_pct"].as<int>(), 40);
  CHECK(std::string(st["light"]["level_source"] | "") == "fase");
}

TEST_CASE("nivel: manual, atajo y regla; OFF gana y el sensor no aplica") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m, true, false, false);
  auto doc = phases_of(m);
  doc["phases"][0]["light_pct"] = 80;
  CHECK_EQ(post_phases(m, doc).status, 200);
  const WallTime day = cptest::at(10, 0);
  m.tick(day, 2000);
  take_cmds(m);
  CHECK_EQ(api(m, "POST", "manual", R"({"output":"pot/luces","on":true,"level":70})").status, 200);
  m.tick(day, 3000);
  auto st = state_of(m, day, 3000);
  CHECK(std::string(st["light"]["level_source"] | "") == "manual");
  CHECK_EQ(st["light"]["level_pct"].as<int>(), 70);
  CHECK(std::string(st["light"]["state"] | "") == "on");
  CHECK_EQ(api(m, "POST", "auto", R"({"output":"pot/luces"})").status, 200);
  m.tick(day, 4000);
  st = state_of(m, day, 4000);
  CHECK(std::string(st["light"]["level_source"] | "") == "fase");
  CHECK_EQ(api(m, "POST", "shortcuts", R"({"shortcuts":[{"id":"s","name":"Bajo","minutes":5,"actions":[{"target":"luz","do":"level","percent":30}]}]})").status, 200);
  CHECK_EQ(api(m, "POST", "shortcut", R"({"id":"s"})", day, 5000).status, 200);
  st = state_of(m, day, 5000);
  CHECK(std::string(st["light"]["level_source"] | "") == "atajo");
  CHECK_EQ(st["light"]["level_pct"].as<int>(), 30);
  CHECK_EQ(api(m, "POST", "shortcut/stop", "{}", day, 6000).status, 200);
  st = state_of(m, day, 6000);
  CHECK(std::string(st["light"]["level_source"] | "") == "fase");
  CHECK_EQ(api(m, "POST", "rules", R"({"rules":[{"id":"dim","enabled":true,"when":{"kind":"sensor","key":"p/temp","compare":"above","value":10},"do":[{"kind":"dim","output":"pot/luces","percent":40}]}]})").status, 200);
  sse(m, R"({"id":"sensor/T","name":"T","state":"0","value":0})", 1, day, 6500);
  m.tick(day, 6500);
  sse(m, R"({"id":"sensor/T","name":"T","state":"30","value":30})", 1, day, 7000);
  m.tick(day, 7000);
  st = state_of(m, day, 7000);
  CHECK(std::string(st["light"]["level_source"] | "") == "regla");
  CHECK_EQ(st["light"]["level_pct"].as<int>(), 40);
  sse(m, R"({"id":"sensor/T","name":"T","state":"0","value":0})", 1, day, 8000);
  m.tick(day, 8000);
  st = state_of(m, day, 8000);
  CHECK(std::string(st["light"]["level_source"] | "") == "regla");
  CHECK_EQ(api(m, "POST", "manual", R"({"output":"pot/luces","on":false})").status, 200);
  m.tick(day, 9000);
  st = state_of(m, day, 9000);
  CHECK(st["light"]["level_pct"].isNull());
  CHECK(st["light"]["level_source"].isNull());
  CHECK(std::string(st["light"]["state"] | "") == "on");
  CHECK(st["light"]["power"]["maintenance"] == true);
  auto room = parse(api(m, "GET", "room").body);
  room["light_mode"] = "sensor";
  room["light_maintenance"] = false;
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  take_cmds(m);
  m.tick(day, 10000);
  CHECK(!path_has(take_cmds(m), "brightness"));
  CHECK_EQ(phases_of(m)["phases"][0]["light_pct"].as<int>(), 80);
}

TEST_CASE("nivel: 0 h no es dia y 24 h prepara sin flanco") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m);
  auto doc = phases_of(m);
  doc["phases"][0]["light_minutes"] = 0;
  doc["phases"][0]["light_pct"] = 60;
  CHECK_EQ(post_phases(m, doc).status, 200);
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  room["leaf_offset"] = -2;
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  espera(m, false, 60, cptest::at(10, 0), 1500);
  sse(m, sw("Lamparas", false), 1, cptest::at(10, 0), 1600);
  m.tick(cptest::at(10, 0), 2000);
  auto st = state_of(m, cptest::at(10, 0), 2000);
  CHECK(std::string(st["light"]["state"] | "") == "off");
  CHECK_EQ(st["leaf_offset_now"].as<float>(), 0.0f);
  auto cmds = take_cmds(m);
  CHECK(!path_has(cmds, "Lamparas"));
  doc = phases_of(m);
  doc["phases"][0]["light_minutes"] = 1440;
  CHECK_EQ(post_phases(m, doc).status, 200);
  m.tick(cptest::at(3, 0), 3000);
  cmds = take_cmds(m);
  CHECK(path_has(cmds, "Lamparas"));
  CHECK(path_has(cmds, "turn_on"));
  st = state_of(m, cptest::at(3, 0), 3000);
  CHECK(std::string(st["light"]["state"] | "") == "on");
  CHECK_NEAR(st["leaf_offset_now"].as<float>(), -2.0f, 0.01);
}

TEST_CASE("alimentacion: reiniciar el master con lamparas ON no corta las luces") {
  ConfigStore s;
  const WallTime day = cptest::at(10, 0);
  {
    Master first(&s, nullptr, nullptr);
    first.begin();
    equip(first);
    auto phases = phases_of(first);
    phases["phases"][0]["light_pct"] = 55;
    CHECK_EQ(post_phases(first, phases).status, 200);
    auto room = parse(api(first, "GET", "room").body);
    room["light_power_key"] = "pot/lamparas";
    CHECK_EQ(api(first, "POST", "room", dump(room)).status, 200);
    sse(first, sw("Lamparas", true), 1, day, 1000);
    first.tick(day, 1000);
  }
  Master restarted(&s, nullptr, nullptr);
  restarted.begin();
  restarted.tick(day, 1000);
  CHECK(!restarted.room().light_preparing());
  CHECK(!path_has(take_cmds(restarted), "Luces"));
  sse(restarted, sw("Lamparas", true), 1, day, 2000);
  restarted.tick(day, 2000);
  const auto commands = take_cmds(restarted);
  CHECK(!path_has(commands, "turn_off"));
  CHECK(path_has(commands, "brightness"));
  CHECK(!restarted.room().light_preparing());
}

TEST_CASE("alimentacion: la Potencia se reinicia de dia con el master vivo y las lamparas vuelven a tener energia") {
  // 2026-12-06: la Potencia se reinició de día con el master andando; Lámparas volvió OFF y el master quedó en
  // «Preparando luces» sin volver a mandarla (ya la daba por enviada y una orden base no se reafirma).
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m);
  auto phases = phases_of(m);
  phases["phases"][0]["light_pct"] = 55;
  CHECK_EQ(post_phases(m, phases).status, 200);
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  const WallTime day = cptest::at(10, 0);
  espera(m, false, 0, day, 1000);
  sse(m, sw("Lamparas", true), 1, day, 1000);
  sse(m, R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":140})", 1, day, 1000);
  uint32_t ms = 1000;
  for (int i = 0; i < 120; ++i) m.tick(day, ms += 1000);
  take_cmds(m);
  CHECK(!m.room().light_preparing());
  // Conexión nueva: el relé y el dimmer arrancan apagados.
  ms += 1000;
  espera(m, false, 0, day, ms, 2);
  sse(m, sw("Lamparas", false), 2, day, ms);
  sse(m, R"({"id":"light/Luces","name":"Luces","state":"OFF"})", 2, day, ms);
  uint32_t lamps_at = 0;
  bool level = false;
  for (int i = 0; i < 300 && !level; ++i) {
    m.tick(day, ms += 1000);
    for (auto &c : take_cmds(m)) {
      if (!lamps_at && c.path.find("Lamparas") != std::string::npos && c.path.find("turn_on") != std::string::npos) {
        lamps_at = ms;
        sse(m, sw("Lamparas", true), 2, day, ms);
      }
      if (lamps_at && c.path.find("Luces") != std::string::npos && c.path.find("turn_on") != std::string::npos)
        level = true;
    }
  }
  CHECK(lamps_at != 0);
  CHECK(level);
  CHECK(!m.room().light_preparing());
}

TEST_CASE("alimentacion: se guarda y se cambia sin sensor de luz") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m, true, true, false, false);
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  CHECK_EQ(parse(api(m, "GET", "room").body)["light_power_key"].as<std::string>(), "pot/lamparas");
  CHECK_EQ(m.room().config().light_power_key, std::string("pot/lamparas"));
  room["light_power_key"] = "pot/luces";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  room["light_power_key"] = nullptr;
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  CHECK(m.room().config().light_power_key.empty());
  room["light_power_key"] = "fantasma/no";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 400);
}

TEST_CASE("alimentacion: anticipo, preparar, reporte tarde y corte") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m);
  auto doc = phases_of(m);
  doc["phases"][0]["light_pct"] = 55;
  CHECK_EQ(post_phases(m, doc).status, 200);
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "fantasma/no";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 400);
  CHECK(parse(api(m, "GET", "room").body)["light_power_key"].isNull());
  room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  // Las plantillas esperan salidas que esta sala no tiene (cp-potencia/...): GET no las lista, el respaldo las guarda.
  CHECK_EQ(parse(api(m, "GET", "rules").body)["rules"].size(), 0U);
  auto backup = parse(api(m, "GET", "backup").body);
  JsonArray stored = backup["config"]["rules"]["rules"];
  bool found = false;
  bool leak = false;
  for (JsonObject r : stored) {
    if (std::string(r["id"] | "") == "lamparas-antes-del-dia") {
      found = true;
      CHECK(r["enabled"] == false);
    }
    if (std::string(r["id"] | "") == "fuga-de-luz") leak = true;
  }
  CHECK(found);
  CHECK(leak);
  const WallTime day = cptest::at(10, 0);
  espera(m, true, 0.5, day, 2000);
  auto st = state_of(m, day, 2000);
  CHECK_NEAR(st["light"]["power"]["advance_s"].as<double>(), 1.5, 0.01);
  CHECK(st["light"]["power"]["advance_unknown"] == false);
  espera(m, true, 60, day, 2100);
  st = state_of(m, day, 2100);
  CHECK_NEAR(st["light"]["power"]["advance_s"].as<double>(), 180.0, 0.01);
  espera(m, true, 120, day, 2200);
  st = state_of(m, day, 2200);
  CHECK_NEAR(st["light"]["power"]["advance_s"].as<double>(), 360.0, 0.01);
  espera(m, false, 60, day, 2300);
  st = state_of(m, day, 2300);
  CHECK_NEAR(st["light"]["power"]["advance_s"].as<double>(), 0.0, 0.01);
  espera(m, true, 200, day, 2400);
  st = state_of(m, day, 2400);
  CHECK(st["light"]["power"]["advance_s"].isNull());
  CHECK(st["light"]["power"]["advance_unknown"] == true);
  m.tick(cptest::at(5, 57), 3000);
  auto cmds = take_cmds(m);
  CHECK(!path_has(cmds, "Lamparas"));
  espera(m, true, 60, day, 3100);
  sse(m, sw("Lamparas", false), 1, cptest::at(5, 57), 3200);
  m.tick(cptest::at(5, 57), 4000);
  cmds = take_cmds(m);
  CHECK(path_has(cmds, "Lamparas"));
  CHECK(path_has(cmds, "turn_on"));
  m.tick(cptest::at(2, 0), 5000);
  cmds = take_cmds(m);
  CHECK(!path_has(cmds, "turn_off"));
  m.tick(day, 6000);
  cmds = take_cmds(m);
  CHECK(!path_has(cmds, "turn_off"));
  CHECK(!path_has(cmds, "brightness"));
  st = state_of(m, day, 6000);
  CHECK(st["light"]["power"]["preparing"] == true);
  m.tick(day, 7000);
  cmds = take_cmds(m);
  CHECK(!path_has(cmds, "brightness"));
  sse(m, sw("Lamparas", true), 1, day, 8000);
  m.tick(day, 8000);
  cmds = take_cmds(m);
  CHECK(path_has(cmds, "brightness"));
  st = state_of(m, day, 8000);
  CHECK(std::string(st["light"]["level_source"] | "") == "fase");
  // Sin corte, la alimentación se publica prendida: de noche el dimmer apaga y el relé no es «distinto de la orden».
  CHECK_EQ(on_of(st, "pot/lamparas"), 1);
  CHECK_EQ(api(m, "POST", "light/maintenance", R"({"on":true})").status, 200);
  m.tick(day, 9000);
  st = state_of(m, day, 9000);
  CHECK(st["light"]["power"]["maintenance"] == true);
  CHECK_EQ(on_of(st, "pot/lamparas"), 0);
  CHECK(st["light"]["level_pct"].isNull());
  CHECK(cause_of(st, "pot/luces").find("Alimentación cortada (mantenimiento) · Reanudar") != std::string::npos);
  cmds = take_cmds(m);
  CHECK(path_has(cmds, "turn_off"));
  take_cmds(m);
  sse(m, R"({"id":"sensor/T","name":"T","state":"1","value":1})", 2, day, 10000);
  m.tick(day, 10000);
  cmds = take_cmds(m);
  CHECK(path_has(cmds, "turn_off"));
  CHECK_EQ(api(m, "POST", "light/maintenance", R"({"on":false})").status, 200);
  st = state_of(m, day, 11000);
  CHECK(st["light"]["power"]["maintenance"] == false);
}

TEST_CASE("estado: el corte temporario tiene vencimiento y mantenimiento no") {
  ConfigStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  equip(m);
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  const auto day = cptest::at(10, 0);
  CHECK_EQ(api(m, "POST", "light/maintenance", R"({"on":true,"minutes":30})", day, 1000).status, 200);
  auto power = state_of(m, day, 1000);
  CHECK(power["light"]["power"]["maintenance"] == true);
  CHECK_EQ(power["light"]["power"]["resume_in_s"].as<int>(), 1800);
  Master boot(&store, nullptr, nullptr);
  boot.begin();
  boot.tick(cptest::at(10, 29), 1100);
  CHECK(state_of(boot, cptest::at(10, 29), 1100)["light"]["power"]["maintenance"] == true);
  boot.tick(cptest::at(10, 30), 1200);
  CHECK(state_of(boot, cptest::at(10, 30), 1200)["light"]["power"]["maintenance"] == false);
  CHECK_EQ(api(boot, "POST", "light/maintenance", R"({"on":true})", day, 1300).status, 200);
  power = state_of(boot, day, 1300);
  CHECK(power["light"]["power"]["maintenance"] == true);
  CHECK(power["light"]["power"]["resume_in_s"].isNull());
}

TEST_CASE("salida que no se apaga sin dueño: se publica como la reporta el equipo, no como una orden de apagar") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", false, 1000);
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"pot","links":[{"entity":"sensor/T","key":"p/temp"},{"entity":"switch/Aire","key":"pot/aire","role":"aire","apagar_sin_dueno":false}]})").status, 200);
  const auto day = cptest::at(14, 0);
  auto st = state_of(m, day, 2000);
  CHECK_EQ(on_of(st, "pot/aire"), 0);
  sse(m, sw("Aire", true), 1, day, 3000);
  m.tick(day, 3000);
  st = state_of(m, day, 3000);
  CHECK_EQ(on_of(st, "pot/aire"), 1);
  CHECK(!path_has(take_cmds(m), "turn_off"));
  sse(m, sw("Aire", false), 1, day, 4000);
  m.tick(day, 4000);
  st = state_of(m, day, 4000);
  CHECK_EQ(on_of(st, "pot/aire"), 0);
}

TEST_CASE("alimentacion: el eco de un OFF mandado no corta; el volcado y el silencio tampoco") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m);
  auto doc = phases_of(m);
  doc["phases"][0]["light_pct"] = 50;
  CHECK_EQ(post_phases(m, doc).status, 200);
  auto room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  CHECK_EQ(api(m, "POST", "rules", R"({"rules":[{"id":"corta","enabled":true,"when":{"kind":"sensor","key":"p/temp","compare":"above","value":10},"do":[{"kind":"switch","output":"pot/lamparas","on":false}]}]})").status, 200);
  const WallTime day = cptest::at(10, 0);
  espera(m, false, 60, day, 1000);
  sse(m, R"({"id":"sensor/T","name":"T","state":"0","value":0})", 1, day, 1200);
  m.tick(day, 1500);
  take_cmds(m);
  sse(m, sw("Lamparas", true), 1, day, 2500);
  sse(m, R"({"id":"sensor/T","name":"T","state":"30","value":30})", 1, day, 2600);
  m.tick(day, 3000);
  auto cmds = take_cmds(m);
  CHECK(path_has(cmds, "turn_off"));
  sse(m, sw("Lamparas", false), 1, day, 3500);
  auto st = state_of(m, day, 3500);
  CHECK(st["light"]["power"]["maintenance"] == false);
  Master born(&s, nullptr, nullptr);
  born.begin();
  const WallTime night = cptest::at(2, 0);
  sse(born, sw("Lamparas", false), 4, night, 1000);
  born.tick(night, 2000);
  CHECK(!path_has(take_cmds(born), "Lamparas"));
  st = state_of(born, night, 2000);
  CHECK(st["light"]["power"]["maintenance"] == false);
  born.tick(night, 400000);
  CHECK(state_of(born, night, 400000)["light"]["power"]["maintenance"] == false);
  CHECK(!path_has(take_cmds(born), "Lamparas"));
}

TEST_CASE("alimentacion: regla de fabrica habilitada no prepara") {
  ConfigStore s;
  Master first(&s, nullptr, nullptr);
  first.begin();
  equip(first);
  auto room = parse(api(first, "GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  s.data["room"] = dump(room);
  // De fábrica viene desactivada: se la deja activada en lo guardado. Sin sus salidas GET no las lista: se toman del respaldo.
  const auto bk = parse(api(first, "GET", "backup").body);
  JsonDocument rules;
  rules.set(bk["config"]["rules"]);
  rules.remove("factory_defaults");
  for (JsonObject r : rules["rules"].as<JsonArray>()) r["enabled"] = true;
  s.data["rules"] = dump(rules);
  Master m(&s, nullptr, nullptr);
  m.begin();
  const WallTime day = cptest::at(10, 0);
  sse(m, sw("Lamparas", false), 1, day, 1500);
  m.tick(day, 2000);
  CHECK(!path_has(take_cmds(m), "Lamparas"));
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  m.tick(day, 3000);
  CHECK(path_has(take_cmds(m), "Lamparas"));
}

TEST_CASE("riego: sensor saltea el turno vencido y al volver no lo repite") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m, true, false, true);
  auto room = parse(api(m, "GET", "room").body);
  room["light_mode"] = "sensor";
  auto zones = room["programs"].to<JsonArray>();
  zones.clear();
  auto z = zones.add<JsonObject>();
  z["zone"] = 1;
  z["enabled"] = true;
  z["unit"] = "s";
  z["flow_ml_min"] = 0;
  auto b = z["blocks"].to<JsonArray>().add<JsonObject>();
  b["count"] = 2;
  b["amount"] = 20;
  b["start_min"] = 120;
  b["every_min"] = 30;
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  const WallTime at = cptest::at(8, 1);
  m.tick(at, 2000);
  CHECK(m.room().program_today().empty());
  CHECK(m.room().program_note() == "Las luces van por sensor: el programa no riega");
  CHECK(!m.room().irrigation().running());
  room = parse(api(m, "GET", "room").body);
  CHECK(room["programs"][0]["enabled"] == true);
  room["light_mode"] = "schedule";
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  m.tick(at, 3000);
  bool skipped = false;
  for (const auto &shot : m.room().program_today())
    if (shot.minute == 480) skipped = shot.state == "salteado";
  CHECK(skipped);
  CHECK(!m.room().irrigation().running());
  m.tick(cptest::at(8, 30), 4000);
  bool later = false;
  for (const auto &shot : m.room().program_today())
    if (shot.minute == 510) later = shot.state != "salteado" && shot.state != "pendiente";
  CHECK(later);
}

TEST_CASE("fases: dia 35, hoja, objetivos propios, dos CO2, guardar no activa") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  equip(m, true, false, false);
  const WallTime today = cptest::at(10, 0, 0, 40);
  const std::string started = phase_date(6);
  CHECK_EQ(api(m, "POST", "phases/activate", std::string(R"({"name":"vege","started_on":")") + started + "\"}", today, 1000).status, 200);
  auto st = state_of(m, today, 1000);
  CHECK_EQ(st["phase_progress"]["day"].as<int>(), 35);
  auto room = parse(api(m, "GET", "room").body);
  room["leaf_offset"] = -1.5;
  CHECK_EQ(api(m, "POST", "room", dump(room)).status, 200);
  m.tick(cptest::at(10, 0), 2000);
  CHECK_NEAR(state_of(m, cptest::at(10, 0), 2000)["leaf_offset_now"].as<float>(), -1.5f, 0.01);
  m.tick(cptest::at(2, 0), 3000);
  CHECK_EQ(state_of(m, cptest::at(2, 0), 3000)["leaf_offset_now"].as<float>(), 0.0f);
  const char *controllers =
      R"({"controllers":[
        {"id":"t","variable":"temp","band":1,"source":{"op":"single","points":["p"]},
         "targets":[{"phase":"vege","day":30,"night":null}],"outputs":[{"role":"calefactor","direction":"raises"}]},
        {"id":"c1","variable":"co2","band":50,"source":{"op":"single","points":["gas"]},
         "targets":[{"phase":"vege","day":800,"night":null}],"outputs":[{"role":"co2_valvula","direction":"raises"}]},
        {"id":"c2","variable":"co2","band":50,"source":{"op":"single","points":["gas"]},
         "targets":[{"phase":"vege","day":1200,"night":900}],"outputs":[{"role":"co2_valvula","direction":"raises"}]}
      ]})";
  CHECK_EQ(api(m, "POST", "controllers", controllers).status, 200);
  auto got = parse(api(m, "GET", "controllers").body);
  CHECK(got["controllers"][0]["targets"][0]["night"].isNull());
  CHECK_EQ(got["controllers"][1]["targets"][0]["day"].as<int>(), 800);
  CHECK(got["controllers"][1]["targets"][0]["night"].isNull());
  CHECK_EQ(got["controllers"][2]["targets"][0]["day"].as<int>(), 1200);
  CHECK_EQ(got["controllers"][2]["targets"][0]["night"].as<int>(), 900);
  sse(m, R"({"id":"sensor/T","name":"T","state":"28","value":28})", 1, cptest::at(10, 0), 4000);
  m.tick(cptest::at(10, 0), 4000);
  st = state_of(m, cptest::at(10, 0), 4000);
  float day_target = -1;
  for (JsonObject c : st["controllers"].as<JsonArray>())
    if (std::string(c["id"] | "") == "t" && !c["target"].isNull()) day_target = c["target"].as<float>();
  CHECK_NEAR(day_target, 30.0f, 0.01);
  m.tick(cptest::at(2, 0), 5000);
  st = state_of(m, cptest::at(2, 0), 5000);
  float night_target = -1;
  for (JsonObject c : st["controllers"].as<JsonArray>())
    if (std::string(c["id"] | "") == "t" && !c["target"].isNull()) night_target = c["target"].as<float>();
  CHECK(night_target > 0.0f);
  CHECK(std::fabs(night_target - 30.0f) > 0.5f);
  auto phases = phases_of(m);
  const std::string active = phases["active"] | "";
  phases["active"] = "flora";
  phases["phases"][1]["started_on"] = "2020-01-02";
  CHECK_EQ(post_phases(m, phases).status, 200);
  phases = phases_of(m);
  CHECK(std::string(phases["active"] | "") == active);
  CHECK(std::string(phases["phases"][1]["started_on"] | "") == "2020-01-02");
  CHECK(std::string(phases["phases"][0]["started_on"] | "") == started);
  CHECK(!phases["cycle"].as<JsonArray>().isNull());
  CHECK(phases["cycle"].as<JsonArray>().size() >= 1);
  const std::string on = phase_date(2);
  CHECK_EQ(api(m, "POST", "phases/schedule", std::string(R"({"name":"flora","on":")") + on + R"(","at":"08:00"})").status, 200);
  phases = phases_of(m);
  CHECK(std::string(phases["active"] | "") == active);
  CHECK(std::string(phases["scheduled"]["name"] | "") == "flora");
}
