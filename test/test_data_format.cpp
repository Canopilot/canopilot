#include <algorithm>
#include <map>
#include <ArduinoJson.h>
#include "datalog.h"
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "profile.h"

using namespace cp;
namespace {
WallTime data_wall(int sec) {
  const int32_t day = days_from_civil(2026, 10, 6);
  return {true, int64_t(day) * 86400 + sec + 10800, sec, day};
}
JsonDocument data_json(const std::string &s) {
  JsonDocument d; CHECK(!deserializeJson(d, s)); return d;
}
struct DataStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool fail{false};
  bool load(const std::string &s, std::string &v) override {
    if (!data.count(s)) return false;
    v = data[s]; return true;
  }
  bool save(const std::string &s, const std::string &v) override {
    if (fail) return false;
    data[s] = v; return true;
  }
};
struct DataLogFixture : cptest::FakeLog {
  bool read_day(int32_t day, const ReadCallback &fn) override {
    for (const auto &r : records) if (r.day == day) fn(csv_line(r, "Sala"));
    return true;
  }
};
struct DataFixture {
  DataStore store;
  DataLogFixture log;
  Master m{&store, &log, nullptr};
  DataFixture() {
    m.begin();
    m.on_discovered(DriverKind::ESPHOME, "127.0.0.1", "clima", false, 0);
    CHECK_EQ(post("devices/confirm", R"({"id":"clima","room":"Sala","links":[
      {"entity":"sensor/T","key":"a/temp"},{"entity":"sensor/RH","key":"a/rh"}]})").status, 200);
    log.records.clear();
    m.tick(data_wall(0), 0);
  }
  ApiResponse post(const std::string &path, const std::string &body, int sec = 0) {
    return m.api("POST", "/cp/api/" + path, "", body, data_wall(sec), sec * 1000U);
  }
  void reading(float v, int sec, const std::string &entity = "T") {
    JsonDocument d; d["id"] = "sensor/" + entity; d["value"] = v;
    std::string s; serializeJson(d, s);
    m.on_esphome_event("clima", SseEvent{"state", s, ""}, data_wall(sec), sec * 1000U);
  }
  std::vector<LogRecord> rows(LogKind kind, const std::string &id) const {
    std::vector<LogRecord> out;
    for (const auto &r : log.records) if (r.kind == kind && r.id == id) out.push_back(r);
    return out;
  }
};
}

TEST_CASE("formato de datos: minuto cuenta recepciones iguales y no ticks ni valores viejos") {
  DataFixture f;
  f.reading(1.234567f, 2); f.reading(1.234567f, 5); f.reading(3.234567f, 8);
  for (int sec = 9; sec < 60; ++sec) f.m.tick(data_wall(sec), sec * 1000U);
  CHECK(f.rows(LogKind::SENSOR, "a/temp").empty());
  f.m.tick(data_wall(60), 60000);
  auto rows = f.rows(LogKind::SENSOR, "a/temp"); CHECK_EQ(rows.size(), 1U);
  if (rows.empty()) return;
  CHECK_NEAR(std::stof(rows[0].value), 1.9012337, .000005);
  CHECK(csv_line(rows[0], "Sala").find(",1.234567,3.234567,3") != std::string::npos);
  const auto *ring = f.m.chart().series("a/temp"); CHECK(ring != nullptr);
  if (ring) CHECK_NEAR(ring->back().value, 1.9012337, .000005);
  f.m.tick(data_wall(120), 120000);
  CHECK_EQ(f.rows(LogKind::SENSOR, "a/temp").size(), 1U);
}

TEST_CASE("formato de datos: recepcion en borde pertenece al minuto siguiente") {
  DataFixture f; f.reading(10, 59); f.reading(20, 60);
  f.m.tick(data_wall(60), 60000); f.m.tick(data_wall(120), 120000);
  auto rows = f.rows(LogKind::SENSOR, "a/temp"); CHECK_EQ(rows.size(), 2U);
  if (rows.size() != 2) return;
  CHECK_EQ(rows[0].sec_of_day, 0); CHECK_EQ(rows[1].sec_of_day, 60);
  CHECK_EQ(rows[0].value, std::string("10")); CHECK_EQ(rows[1].value, std::string("20"));
  CHECK(csv_line(rows[0], "Sala").find(",10,10,1") != std::string::npos);
}

TEST_CASE("formato de datos: NaN y retorno tienen una transicion con causa") {
  DataFixture f; f.reading(10, 1); f.reading(NAN, 2); f.reading(NAN, 3);
  f.m.tick(data_wall(4), 4000); f.reading(11, 5); f.m.tick(data_wall(6), 6000);
  auto rows = f.rows(LogKind::EVENT, "sensor:a/temp"); CHECK_EQ(rows.size(), 2U);
  if (rows.size() != 2) return;
  CHECK_EQ(rows[0].value, std::string("gap")); CHECK_EQ(rows[0].cause, std::string("nan"));
  CHECK_EQ(rows[1].value, std::string("recovered")); CHECK_EQ(rows[1].cause, std::string("nan"));
  f.m.tick(data_wall(60), 60000);
  auto sensor = f.rows(LogKind::SENSOR, "a/temp"); CHECK_EQ(sensor.size(), 1U);
  if (!sensor.empty()) CHECK(csv_line(sensor[0], "Sala").find(",10,11,2") != std::string::npos);
}

TEST_CASE("formato de datos: vencimiento no cambia TTL y retorno entre ticks conserva hueco") {
  DataFixture f; f.reading(10, 1);
  f.m.tick(data_wall(181), 181000);
  CHECK(f.rows(LogKind::EVENT, "sensor:a/temp").empty());
  f.m.tick(data_wall(182), 182000); f.m.tick(data_wall(190), 190000); f.reading(10, 191);
  auto rows = f.rows(LogKind::EVENT, "sensor:a/temp"); CHECK_EQ(rows.size(), 2U);
  if (rows.size() == 2) {
    CHECK_EQ(rows[0].cause, std::string("expired")); CHECK_EQ(rows[1].cause, std::string("expired"));
  }
  DataFixture g; g.reading(10, 1); g.reading(11, 182);
  CHECK_EQ(g.rows(LogKind::EVENT, "sensor:a/temp").size(), 2U);
}

TEST_CASE("formato de datos: binario que calla no vence, su minuto lleva cause binary y NaN sigue dando hueco") {
  DataStore store;
  DataLogFixture log;
  Master m{&store, &log, nullptr};
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "127.0.0.1", "clima", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"clima","room":"Sala","links":[{"entity":"binary_sensor/Puerta","key":"a/puerta"}]})",
                 data_wall(0), 0)
               .status,
           200);
  log.records.clear();
  m.tick(data_wall(0), 0);
  const auto door = [&m](const char *json, int sec) {
    m.on_esphome_event("clima", SseEvent{"state", json, ""}, data_wall(sec), sec * 1000U);
  };
  const auto de = [&log](LogKind kind, const std::string &id) {
    std::vector<LogRecord> out;
    for (const auto &r : log.records)
      if (r.kind == kind && r.id == id) out.push_back(r);
    return out;
  };
  // ESPHome sólo publica al cambiar: la puerta cerrada 200 s no es un hueco.
  door(R"({"id":"binary_sensor/Puerta","state":"ON","value":true})", 1);
  m.tick(data_wall(60), 60000);
  m.tick(data_wall(200), 200000);
  CHECK(de(LogKind::EVENT, "sensor:a/puerta").empty());
  auto minutos = de(LogKind::SENSOR, "a/puerta");
  CHECK_EQ(minutos.size(), 1U);
  if (minutos.size() == 1) CHECK_EQ(minutos[0].cause, std::string("binary"));
  // Un valor desconocido sigue siendo hueco, con causa que no es el vencimiento.
  door(R"({"id":"binary_sensor/Puerta","state":"unknown"})", 210);
  auto eventos = de(LogKind::EVENT, "sensor:a/puerta");
  CHECK_EQ(eventos.size(), 1U);
  if (eventos.size() == 1) {
    CHECK_EQ(eventos[0].value, std::string("gap"));
    CHECK(eventos[0].cause != std::string("expired"));
  }
}

TEST_CASE("formato de datos: CSV ISO con offset propio y lector viejo nuevo") {
  LogRecord r; r.time_valid = true; r.day = data_wall(0).day; r.sec_of_day = 60;
  r.epoch_s = data_wall(60).epoch_s; r.kind = LogKind::SENSOR; r.id = "a/temp"; r.value = "1.234567";
  CHECK(csv_line(r, "Sala").find("2026-10-06T00:01:00-03:00,") == 0);
  LogRecord parsed;
  CHECK(read_csv_record("2026-10-06 00:01:00,Sala,sensor,a/temp,1.234567,", -10800, parsed));
  CHECK_EQ(parsed.epoch_s, r.epoch_s);
  CHECK(read_csv_record("2026-10-06T00:01:00-03:00,Sala,sensor,a/temp,1.234567,,1,2,3", 7200, parsed));
  CHECK_EQ(parsed.epoch_s, r.epoch_s);
  CHECK(read_csv_record("2026-10-06T03:01:00Z,Sala,event,note,hello,web", 7200, parsed));
  CHECK_EQ(parsed.epoch_s, r.epoch_s);
  CHECK(!read_csv_record("2026-10-06T00:01:00-25:00,Sala,sensor,a/temp,1,", 0, parsed));
}

TEST_CASE("formato de datos: members y conjunto usado incluso con mismo numero de miembros") {
  for (const char *op : {"average", "min", "max"}) {
    DataFixture f;
    CHECK(f.m.registry().confirm("clima", "clima", "Sala", "clima",
                                {{"sensor/T", "a/temp", ""}, {"sensor/RH", "a/rh", ""}, {"sensor/T-b", "b/temp", ""}}));
    CHECK_EQ(f.post("controllers", std::string(R"({"controllers":[{"id":"t","variable":"temp","band":1,
      "source":{"op":")") + op + R"(","points":["a","b"]}}]})").status, 200);
    f.reading(10, 1); f.m.tick(data_wall(2), 2000);
    auto d = data_json(f.m.api("GET", "/cp/api/state", "", "", data_wall(2), 2000).body);
    CHECK_EQ(d["controllers"][0]["members"]["used"].as<int>(), 1);
    CHECK_EQ(d["controllers"][0]["members"]["expected"].as<int>(), 2);
    const auto before = f.rows(LogKind::EVENT, "members:t").size();
    f.m.room().on_sensor("b/temp", 20, 3000); f.m.tick(data_wall(3), 3000);
    f.reading(NAN, 4); f.m.tick(data_wall(4), 4000);
    f.m.room().on_sensor("b/temp", NAN, 5000); f.reading(10, 5); f.m.tick(data_wall(5), 5000);
    CHECK_EQ(f.rows(LogKind::EVENT, "members:t").size(), before + 3);
    f.m.tick(data_wall(6), 6000); CHECK_EQ(f.rows(LogKind::EVENT, "members:t").size(), before + 3);
  }
}

TEST_CASE("formato de datos: notas conservan texto actor CSV e history sin duplicacion") {
  DataFixture f;
  const std::string text = "cambié agua, \"80 L\"\nsegunda línea";
  JsonDocument req; req["text"] = text; std::string body; serializeJson(req, body);
  CHECK_EQ(f.post("note", body, 1).status, 200);
  CHECK_EQ(f.post("note", R"({"text":"otro","actor":"usuario"})", 2).status, 200);
  auto rows = f.rows(LogKind::EVENT, "note"); CHECK_EQ(rows.size(), 2U);
  if (rows.size() != 2) return;
  CHECK_EQ(rows[0].value, text); CHECK_EQ(rows[0].cause, std::string("web"));
  CHECK_EQ(rows[1].cause, std::string("usuario"));
  LogRecord parsed; CHECK(read_csv_record(csv_line(rows[0], "Sala"), 0, parsed)); CHECK_EQ(parsed.value, text);
  auto d = data_json(f.m.api("GET", "/cp/api/history", "hours=6", "", data_wall(3), 3000).body);
  size_t notes = 0;
  for (JsonArrayConst e : d["events"].as<JsonArrayConst>()) if (e[1] == "note") ++notes;
  CHECK_EQ(notes, 2U);
  auto short_history = data_json(f.m.api("GET", "/cp/api/history", "", "", data_wall(3), 3000).body);
  notes = 0;
  for (JsonObjectConst e : short_history["events"].as<JsonArrayConst>()) if (e["id"] == "note") ++notes;
  CHECK_EQ(notes, 2U);
}

TEST_CASE("formato de datos: notas se leen de nueva a vieja, con fase, y sobreviven al reinicio") {
  DataFixture f;
  CHECK_EQ(f.post("note", R"({"text":"primera"})", 1).status, 200);
  CHECK_EQ(f.post("note", R"({"text":"segunda","actor":"bot"})", 2).status, 200);
  const auto phase = data_json(f.m.api("GET", "/cp/api/state", "", "", data_wall(3), 3000).body)["phase"].as<std::string>();
  auto d = data_json(f.m.api("GET", "/cp/api/notes", "", "", data_wall(3), 3000).body);
  CHECK_EQ(d["notes"].size(), 2U);
  CHECK_EQ(d["notes"][0]["text"].as<std::string>(), std::string("segunda"));
  CHECK_EQ(d["notes"][0]["actor"].as<std::string>(), std::string("bot"));
  CHECK_EQ(d["notes"][1]["actor"].as<std::string>(), std::string("web"));
  CHECK_EQ(d["notes"][0]["epoch"].as<int64_t>(), data_wall(2).epoch_s);
  CHECK_EQ(d["notes"][0]["phase"].as<std::string>(), phase);
  CHECK(d["notes"][0]["phase_day"].isNull() || d["notes"][0]["phase_day"].as<int>() >= 1);
  CHECK_EQ(d["capacity"].as<int>(), 50);
  Master again(&f.store, &f.log, nullptr); again.begin();
  auto r = data_json(again.api("GET", "/cp/api/notes", "", "", data_wall(4), 4000).body);
  CHECK_EQ(r["notes"].size(), 2U);
  CHECK_EQ(r["notes"][0]["text"].as<std::string>(), std::string("segunda"));
  CHECK_EQ(r["notes"][1]["epoch"].as<int64_t>(), data_wall(1).epoch_s);
}

TEST_CASE("formato de datos: notas guardan las ultimas 50 y el CSV todas") {
  DataFixture f;
  for (int i = 0; i < 53; ++i)
    CHECK_EQ(f.post("note", "{\"text\":\"n" + std::to_string(i) + "\"}", i).status, 200);
  auto d = data_json(f.m.api("GET", "/cp/api/notes", "", "", data_wall(60), 60000).body);
  CHECK_EQ(d["notes"].size(), 50U);
  CHECK_EQ(d["notes"][0]["text"].as<std::string>(), std::string("n52"));
  CHECK_EQ(d["notes"][49]["text"].as<std::string>(), std::string("n3"));
  CHECK_EQ(f.rows(LogKind::EVENT, "note").size(), 53U);
}

TEST_CASE("formato de datos: nota invalida o sin almacenamiento no afirma guardado") {
  DataFixture f;
  for (const char *body : {"{}", "{\"text\":\"\"}", "{\"text\":12}", "{\"text\":\"x\",\"actor\":false}"})
    CHECK_EQ(f.post("note", body).status, 400);
  CHECK(f.rows(LogKind::EVENT, "note").empty());
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/note", "", R"({"text":"x"})", data_wall(0), 0).status, 503);
}

TEST_CASE("formato de datos: config una auditoria por guardado con cambios, con antes despues actor motivo") {
  DataFixture f;
  CHECK_EQ(f.post("settings", R"({"mqtt_port":1884,"actor":"usuario","reason":"prueba"})", 1).status, 200);
  auto rows = f.rows(LogKind::EVENT, "config"); CHECK_EQ(rows.size(), 1U);
  if (rows.empty()) return;
  auto d = data_json(rows[0].value);
  CHECK_EQ(d["actor"].as<std::string>(), std::string("usuario"));
  CHECK_EQ(d["reason"].as<std::string>(), std::string("prueba"));
  CHECK_EQ(d["changes"][0]["key"].as<std::string>(), std::string("settings/mqtt_port"));
  CHECK_EQ(d["changes"][0]["before"].as<int>(), 1883); CHECK_EQ(d["changes"][0]["after"].as<int>(), 1884);
  CHECK_EQ(f.post("settings", R"({"mqtt_port":1884})", 2).status, 200);
  // Un guardado sin cambios no deja evento: el log sólo registra lo que cambió.
  CHECK_EQ(f.rows(LogKind::EVENT, "config").size(), 1U);
  f.store.fail = true;
  CHECK_EQ(f.post("settings", R"({"mqtt_port":1885})", 3).status, 500);
  CHECK_EQ(f.rows(LogKind::EVENT, "config").size(), 1U);
}

TEST_CASE("formato de datos: claves secretas cambian sin copiar credenciales al log") {
  DataFixture f;
  CHECK_EQ(f.post("settings", R"({"telegram_token":"123:never-log-me"})", 1).status, 200);
  auto rows = f.rows(LogKind::EVENT, "config"); CHECK_EQ(rows.size(), 1U);
  if (rows.empty()) return;
  CHECK(rows[0].value.find("never-log-me") == std::string::npos);
  CHECK(rows[0].value.find("telegram_token") != std::string::npos);
}

TEST_CASE("formato de datos: guardar varias secciones agrupa las claves en un solo EVENT") {
  DataFixture f;
  CHECK_EQ(f.post("room", R"({"id":"otro","light_mode":"schedule","on_lux":100,"off_lux":50,"actor":"usuario"})", 1).status, 200);
  auto rows = f.rows(LogKind::EVENT, "config"); CHECK_EQ(rows.size(), 1U);
  if (rows.empty()) return;
  auto d = data_json(rows[0].value);
  bool room = false, device = false;
  for (JsonObjectConst c : d["changes"].as<JsonArrayConst>()) {
    room = room || c["key"] == "room/id";
    device = device || c["key"] == "devices/devices/0/room";
  }
  CHECK(room); CHECK(device);
}

TEST_CASE("formato de datos: una señal agregada o sacada en el medio es un solo cambio en el evento config") {
  DataFixture f;
  auto confirm = [&f](const std::string &links, int sec) {
    f.log.records.clear();
    CHECK_EQ(f.post("devices/confirm", R"({"id":"clima","room":"Sala","links":[)" + links + "]}", sec).status, 200);
    auto rows = f.rows(LogKind::EVENT, "config"); CHECK_EQ(rows.size(), 1U);
    return rows.empty() ? JsonDocument() : data_json(rows[0].value);
  };
  const std::string t = R"({"entity":"sensor/T","key":"a/temp"})", rh = R"({"entity":"sensor/RH","key":"a/rh"})",
                    co2 = R"({"entity":"sensor/CO2","key":"a/co2"})";

  auto d = confirm(t + "," + co2 + "," + rh, 1);
  CHECK_EQ(d["changes"].size(), 1U);
  CHECK_EQ(d["changes"][0]["key"].as<std::string>(), std::string("devices/devices/0/links/1"));
  CHECK(d["changes"][0]["before"].isNull());
  CHECK_EQ(d["changes"][0]["after"]["entity"].as<std::string>(), std::string("sensor/CO2"));

  d = confirm(t + "," + rh, 2);
  CHECK_EQ(d["changes"].size(), 1U);
  CHECK_EQ(d["changes"][0]["key"].as<std::string>(), std::string("devices/devices/0/links/1"));
  CHECK_EQ(d["changes"][0]["before"]["entity"].as<std::string>(), std::string("sensor/CO2"));
  CHECK(d["changes"][0]["after"].isNull());

  // Cambiar sólo el orden también queda anotado.
  d = confirm(rh + "," + t, 3);
  CHECK(d["changes"].size() > 0U);
}

TEST_CASE("formato de datos: sin hora y rollover no inventa fecha ni cuenta ticks") {
  cptest::FakeLog log; Master m(nullptr, &log, nullptr); m.begin();
  const uint32_t start = 0xFFFFFF00U;
  m.room().on_sensor("a/temp", 10, start);
  m.room().on_sensor("a/temp", 20, start + 2000U);
  m.tick({}, start + 59000U);
  size_t samples = 0;
  for (const auto &r : log.records) samples += r.kind == LogKind::SENSOR && r.id == "a/temp";
  CHECK_EQ(samples, 0U);
  m.tick({}, start + 60000U);
  for (const auto &r : log.records) if (r.kind == LogKind::SENSOR && r.id == "a/temp") {
    ++samples; CHECK(!r.time_valid); CHECK_EQ(r.value, std::string("15"));
    CHECK(csv_line(r, "Sala").find(",10,20,2") != std::string::npos);
  }
  CHECK_EQ(samples, 1U);
}

TEST_CASE("extra-datos: data conserva epoch media y agrega min max n sin rellenar huecos") {
  DataFixture f; f.reading(10, 1); f.reading(10, 2); f.reading(22, 3);
  f.m.tick(data_wall(60), 60000); f.m.tick(data_wall(120), 120000);
  auto d = data_json(f.m.api("GET", "/cp/api/data", "key=a/temp", "", data_wall(120), 120000).body);
  CHECK_EQ(d["samples"].size(), 1U);
  auto s = d["samples"][0];
  CHECK_EQ(s[0].as<int64_t>(), data_wall(0).epoch_s); CHECK_NEAR(s[1].as<float>(), 14, .00001);
  CHECK_EQ(s.size(), 5U); CHECK_NEAR(s[2].as<float>(), 10, .00001);
  CHECK_NEAR(s[3].as<float>(), 22, .00001); CHECK_EQ(s[4].as<int>(), 3);
}

TEST_CASE("extra-datos: snapshot derivado conserva n cero y no lo confunde con registro viejo") {
  DataFixture f; f.reading(25, 1); f.reading(60, 1, "RH"); f.m.tick(data_wall(61), 61000);
  auto d = data_json(f.m.api("GET", "/cp/api/data", "key=a/vpd", "", data_wall(61), 61000).body);
  CHECK_EQ(d["samples"].size(), 1U);
  const auto s = d["samples"][0];
  CHECK_EQ(s[0].as<int64_t>(), data_wall(61).epoch_s); CHECK(s[1].as<float>() > 0);
  CHECK_EQ(s[4].as<int>(), 0); CHECK(s[4].is<unsigned>());
  CHECK_NEAR(s[2].as<float>(), s[1].as<float>(), .00001);
  CHECK_NEAR(s[3].as<float>(), s[1].as<float>(), .00001);
  auto state = data_json(f.m.api("GET", "/cp/api/state", "", "", data_wall(61), 61000).body);
  bool physical = false, derived = false;
  for (JsonObjectConst sensor : state["sensors"].as<JsonArrayConst>()) {
    if (sensor["key"] == "a/temp") physical = sensor["derived"].is<bool>() && !sensor["derived"].as<bool>();
    if (sensor["key"] == "a/vpd") derived = sensor["derived"].as<bool>();
  }
  CHECK(physical); CHECK(derived);
  ChartRing legacy; legacy.add("a/temp", 1, 20);
  CHECK(std::isnan(legacy.series("a/temp")->back().min));
  CHECK(std::isnan(legacy.series("a/temp")->back().max));
}

TEST_CASE("extra-datos: members identifica incluidos excluidos y pares VPD vencidos") {
  DataFixture f;
  CHECK(f.m.registry().confirm("clima", "clima", "Sala", "clima",
                              {{"sensor/T", "a/temp", ""}, {"sensor/RH", "a/rh", ""},
                               {"sensor/T-b", "b/temp", ""}, {"sensor/RH-b", "b/rh", ""}}));
  CHECK_EQ(f.post("controllers", R"({"controllers":[{"id":"v","variable":"vpd","band":0.1,
    "source":{"op":"average","points":["a","b"]}}]})").status, 200);
  f.reading(25, 1); f.reading(60, 1, "RH"); f.m.tick(data_wall(2), 2000);
  auto d = data_json(f.m.api("GET", "/cp/api/state", "", "", data_wall(2), 2000).body);
  CHECK_EQ(d["controllers"][0]["members"]["included"][0].as<std::string>(), std::string("a"));
  CHECK_EQ(d["controllers"][0]["members"]["excluded"][0].as<std::string>(), std::string("b"));
  f.reading(NAN, 3, "RH"); f.m.tick(data_wall(3), 3000);
  d = data_json(f.m.api("GET", "/cp/api/state", "", "", data_wall(3), 3000).body);
  CHECK_EQ(d["controllers"][0]["members"]["included"].size(), 0U);
  CHECK_EQ(d["controllers"][0]["members"]["excluded"].size(), 2U);
}

TEST_CASE("extra-datos: history observado opt in conserva orden y no duplica disco RAM") {
  DataFixture f;
  f.m.room().on_device_state("potencia/deshumidificador", true, data_wall(1), 1000);
  f.m.room().on_device_state("potencia/deshumidificador", false, data_wall(2), 2000);
  auto normal = data_json(f.m.api("GET", "/cp/api/history", "hours=6", "", data_wall(3), 3000).body);
  for (JsonArrayConst e : normal["events"].as<JsonArrayConst>()) CHECK(e[4] != "observed");
  auto d = data_json(f.m.api("GET", "/cp/api/history", "hours=6&observed=1", "", data_wall(3), 3000).body);
  size_t observed = 0;
  for (JsonArrayConst e : d["events"].as<JsonArrayConst>()) if (e[4] == "observed") {
    ++observed; CHECK(e[5].is<bool>()); CHECK_EQ(e[5].as<bool>(), e[2] == "on");
  }
  CHECK_EQ(observed, 2U);
  // Lectura sólo desde disco: sin el ring del master que recibió la observación.
  Master restarted(&f.store, &f.log, nullptr); restarted.begin();
  d = data_json(restarted.api("GET", "/cp/api/history", "hours=6&observed=1", "", data_wall(3), 3000).body);
  observed = 0;
  for (JsonArrayConst e : d["events"].as<JsonArrayConst>()) if (e[4] == "observed") ++observed;
  CHECK_EQ(observed, 2U);
}
