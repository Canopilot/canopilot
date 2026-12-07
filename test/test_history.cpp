#include <filesystem>
#include <fstream>
#include <deque>
#include <sys/stat.h>

#include "datalog.h"
#include "harness.h"
#include "master.h"
#include "profile.h"

// El wrapper PC real, extraído por el runner existente (sin red; lector nativo del host).
#include "../sim/master_host/history_reader.h"

namespace history_pc {
#include "audit-filelog.inc"
}

using namespace cp;
namespace {
constexpr int64_t kOffset = -3 * 3600;
WallTime wall_at(int32_t day, int32_t sec) {
  return {true, static_cast<int64_t>(day) * 86400 + sec - kOffset, sec, day};
}
WallTime wall_at_offset(int32_t day, int32_t sec, int32_t offset) {
  return {true, static_cast<int64_t>(day) * 86400 + sec - offset, sec, day};
}

struct HistoryFixture {
  history_pc::FileLog log;
  Master master{nullptr, &log, nullptr};
  const int32_t day = days_from_civil(2026, 9, 13);
  WallTime now = wall_at(day, 6 * 3600);
  HistoryFixture() {
    static unsigned counter = 0;
    log.dir = ".build/history-test-" + std::to_string(++counter);
    std::filesystem::create_directories(log.dir);
    master.begin();
  }
  ~HistoryFixture() { std::filesystem::remove_all(log.dir); }
  void row(int32_t d, int32_t sec, const std::string &key, const std::string &value,
           LogKind kind = LogKind::SENSOR, const std::string &cause = "") {
    row_at_offset(d, sec, static_cast<int32_t>(kOffset), key, value, kind, cause);
  }
  void row_at_offset(int32_t d, int32_t sec, int32_t offset, const std::string &key, const std::string &value,
                     LogKind kind = LogKind::SENSOR, const std::string &cause = "") {
    const auto w = wall_at_offset(d, sec, offset);
    LogRecord r;
    r.time_valid = true; r.epoch_s = w.epoch_s; r.day = d; r.sec_of_day = sec;
    r.kind = kind; r.id = key; r.value = value; r.cause = cause;
    log.append(r);
  }
  void aggregate_row(int32_t d, int32_t sec, const std::string &key, float value, float min, float max, uint32_t n) {
    aggregate_row_at_offset(d, sec, static_cast<int32_t>(kOffset), key, value, min, max, n);
  }
  void aggregate_row_at_offset(int32_t d, int32_t sec, int32_t offset, const std::string &key, float value,
                               float min, float max, uint32_t n) {
    const auto w = wall_at_offset(d, sec, offset);
    LogRecord r;
    r.time_valid = true; r.epoch_s = w.epoch_s; r.day = d; r.sec_of_day = sec;
    r.kind = LogKind::SENSOR; r.id = key; r.value = std::to_string(value); r.aggregate = true;
    r.min = min; r.max = max; r.n = n;
    log.append(r);
  }
  void context(int32_t d, int32_t sec, int32_t offset, const Phase &phase, uint64_t seq = 0) {
    const auto w = wall_at_offset(d, sec, offset);
    JsonDocument value;
    value["v"] = 1;
    value["utc_offset_s"] = offset;
    if (seq != 0) value["seq"] = seq;
    JsonObject saved_phase = value["phase"].to<JsonObject>();
    write_phase(saved_phase, phase);
    saved_phase.remove("started_on");
    write_controllers(value["controllers"].to<JsonObject>(), std::vector<ControllerConfig>{});
    LogRecord r;
    r.time_valid = true; r.epoch_s = w.epoch_s; r.day = d; r.sec_of_day = sec;
    r.kind = LogKind::EVENT; r.id = "analysis_context"; r.cause = "";
    serializeJson(value, r.value);
    log.append(r);
  }
  void raw(int32_t d, const std::string &line) {
    std::ofstream out(daily_file_name(d, log.dir), std::ios::binary | std::ios::app);
    out << line;
  }
  ApiResponse get(const std::string &query) {
    return master.api("GET", "/cp/api/history", query, "", now, 0);
  }
  JsonDocument json(const std::string &query) {
    const auto r = get(query);
    CHECK_EQ(r.status, 200);
    JsonDocument doc;
    CHECK(!deserializeJson(doc, r.body));
    return doc;
  }
};
}

TEST_CASE("history: buckets y promedios de T HR VPD en los tres rangos") {
  for (int hours : {6, 24, 168}) {
    HistoryFixture f;
    f.now = wall_at(f.day, 0);
    const int width = hours * 3600 / 360;
    const int64_t from = f.now.epoch_s - hours * 3600;
    const int32_t start_day = f.day - hours / 24 - (hours % 24 ? 1 : 0);
    const int32_t start_sec = hours % 24 ? 18 * 3600 : 0;
    f.row(start_day, start_sec, "a/temp", "10");
    f.row(start_day, start_sec + width - 1, "a/temp", "30");
    f.row(start_day, start_sec + width, "a/temp", "50");
    f.row(start_day, start_sec, "a/rh", "60");
    f.row(start_day, start_sec, "a/vpd", "1.25");
    auto doc = f.json("keys=a/temp,a/rh,a/vpd&hours=" + std::to_string(hours));
    CHECK_EQ(doc["bucket_s"].as<int>(), width);
    CHECK_EQ(doc["from"].as<int64_t>(), from);
    CHECK_EQ(doc["to"].as<int64_t>(), f.now.epoch_s);
    CHECK_EQ(doc["series"]["a/temp"].size(), 2U);
    CHECK_EQ(doc["series"]["a/temp"][0][0].as<int64_t>(), from);
    CHECK_NEAR(doc["series"]["a/temp"][0][1].as<double>(), 20, .001);
    CHECK_NEAR(doc["series"]["a/temp"][1][1].as<double>(), 50, .001);
    CHECK_NEAR(doc["series"]["a/rh"][0][1].as<double>(), 60, .001);
    CHECK_NEAR(doc["series"]["a/vpd"][0][1].as<double>(), 1.25, .001);
  }
}

TEST_CASE("history: cambiar el rótulo SHT conserva las series TEMP y RH por sus claves") {
  HistoryFixture f;
  f.row(f.day, 3600, "sht-a/temp", "24.5");
  f.row(f.day, 3600, "sht-a/rh", "55.2");
  f.row(f.day, 3660, "sht-a/temp", "25.0");
  f.row(f.day, 3660, "sht-a/rh", "54.8");
  auto before = f.json("keys=sht-a/temp,sht-a/rh&hours=6");
  CHECK_EQ(f.master.api("POST", "/cp/api/point-name", "", R"({"point":"sht-a","name":"Clima"})", f.now, 0).status, 200);
  auto after = f.json("keys=sht-a/temp,sht-a/rh&hours=6");
  for (const char *key : {"sht-a/temp", "sht-a/rh"}) {
    CHECK_EQ(after["series"][key].size(), before["series"][key].size());
    CHECK_EQ(after["series"][key].size(), 2U);
    CHECK_EQ(after["series"][key][0][0].as<int64_t>(), before["series"][key][0][0].as<int64_t>());
    CHECK_NEAR(after["series"][key][0][1].as<double>(), before["series"][key][0][1].as<double>(), .001);
    CHECK_NEAR(after["series"][key][1][1].as<double>(), before["series"][key][1][1].as<double>(), .001);
  }
}

TEST_CASE("history stats opt-in: pondera por n, conserva minmax reales y cobertura; default intacto") {
  HistoryFixture f;
  f.aggregate_row(f.day, 10, "a/temp", 10, 8, 12, 2);
  f.aggregate_row(f.day, 30, "a/temp", 30, 26, 34, 6);
  auto legacy = f.json("keys=a/temp&hours=6");
  CHECK_EQ(legacy["series"]["a/temp"][0].size(), 2U);
  CHECK_NEAR(legacy["series"]["a/temp"][0][1].as<double>(), 20, .001);
  auto stats = f.json("keys=a/temp,a/rh&hours=6&stats=1");
  CHECK_EQ(stats["series"]["a/temp"][0].size(), 9U);
  CHECK_NEAR(stats["series"]["a/temp"][0][1].as<double>(), 25, .001);
  CHECK_NEAR(stats["series"]["a/temp"][0][2].as<double>(), 8, .001);
  CHECK_NEAR(stats["series"]["a/temp"][0][3].as<double>(), 34, .001);
  CHECK_EQ(stats["series"]["a/temp"][0][4].as<uint32_t>(), 8U);
  CHECK_EQ(stats["series"]["a/temp"][0][5].as<uint32_t>(), 2U);
  CHECK_EQ(stats["series"]["a/temp"][0][6].as<int>(), 60);
  CHECK_EQ(stats["series"]["a/temp"][0][7].as<uint32_t>(), 8U);
  CHECK_EQ(stats["series"]["a/temp"][0][8].as<uint32_t>(), 0U);
  CHECK_EQ(stats["series"]["a/rh"].size(), 0U);
  CHECK_NEAR(stats["cycle_stats"]["a/temp"]["unknown"]["avg"].as<double>(), 25, .001);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["n"].as<uint32_t>(), 8U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["samples"].as<uint32_t>(), 2U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 60U);
  CHECK(stats["cycle_stats"]["a/rh"]["unknown"]["avg"].isNull());
  CHECK_EQ(stats["contexts"].size(), 1U);
  CHECK_EQ(f.get("keys=a/temp&hours=6&stats=wat").status, 400);
}

TEST_CASE("history stats: CSV y ring de RAM representan una sola muestra original") {
  HistoryFixture f;
  const auto sample_time = wall_at(f.day, 10 * 3600);
  f.master.room().on_sensor("a/temp", 20, 1000U, sample_time);
  f.master.room().tick(wall_at(f.day, 10 * 3600 + 60), 61000U);
  f.now = wall_at(f.day, 11 * 3600);

  const auto legacy = f.json("keys=a/temp&hours=6");
  CHECK_NEAR(legacy["series"]["a/temp"][0][1].as<double>(), 20, .001);
  const auto stats = f.json("keys=a/temp&hours=6&stats=1");
  CHECK_NEAR(stats["cycle_stats"]["a/temp"]["unknown"]["avg"].as<double>(), 20, .001);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["n"].as<uint32_t>(), 1U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 60U);
}

TEST_CASE("history stats: snapshots sobreviven reinicio y anclan fase y offset históricos") {
  HistoryFixture f;
  f.master.tick(wall_at(f.day - 1, 20 * 3600), 1000U);  // primer contexto válido: vege
  f.master.tick(wall_at(f.day, 0), 4U * 60U * 60U * 1000U + 1000U);  // ancla local diaria

  Master restarted(nullptr, &f.log, nullptr);
  restarted.begin();
  const auto changed = wall_at(f.day, 3 * 3600);
  CHECK_EQ(restarted.api("POST", "/cp/api/phases/activate", "",
      "{\"name\":\"flora\",\"started_on\":\"2026-09-13\"}", changed, 5U * 60U * 60U * 1000U).status, 200);
  const auto offset_changed = wall_at_offset(f.day, 7 * 3600, 3600);
  CHECK_EQ(restarted.api("GET", "/cp/api/state", "", "", offset_changed,
                         5U * 60U * 60U * 1000U).status, 200);

  f.row(f.day, 2 * 3600, "a/temp", "20");  // vege, noche, antes del cambio de fase
  f.row_at_offset(f.day, 8 * 3600, 3600, "a/temp", "60");  // flora, día, después del cambio de offset
  const auto now = wall_at_offset(f.day, 12 * 3600, 3600);
  const auto response = restarted.api("GET", "/cp/api/history", "keys=a/temp&hours=6&stats=1", "", now,
                                      9U * 60U * 60U * 1000U);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  CHECK_EQ(doc["contexts"].size(), 3U);  // predecessor vege y dos cambios válidos en el mismo instante UTC
  CHECK_EQ(doc["contexts"][0]["phase"]["name"].as<std::string>(), std::string("vege"));
  CHECK_EQ(doc["contexts"][1]["phase"]["name"].as<std::string>(), std::string("flora"));
  CHECK_EQ(doc["contexts"][1]["utc_offset_s"].as<int>(), -10800);
  CHECK_EQ(doc["contexts"][2]["utc_offset_s"].as<int>(), 3600);
  CHECK(doc["contexts"][0]["controllers"]["controllers"].is<JsonArray>());
  CHECK_NEAR(doc["cycle_stats"]["a/temp"]["night"]["avg"].as<double>(), 20, .001);
  CHECK_NEAR(doc["cycle_stats"]["a/temp"]["day"]["avg"].as<double>(), 60, .001);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["night"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["day"]["samples"].as<uint32_t>(), 1U);
}

TEST_CASE("history stats: agregado que cruza una edición queda unknown; derivado n cero pesa como snapshot") {
  HistoryFixture f;
  Phase vege = f.master.room().phases().active();
  Phase flora = vege;
  flora.light_minutes = 12 * 60;
  f.context(f.day, 0, static_cast<int32_t>(kOffset), vege);
  f.aggregate_row_at_offset(f.day, 10, static_cast<int32_t>(kOffset), "a/temp", 20, 18, 22, 3);
  f.context(f.day, 40, static_cast<int32_t>(kOffset), flora);
  f.aggregate_row_at_offset(f.day, 50, static_cast<int32_t>(kOffset), "a/temp", 25, 24, 26, 0);

  auto stats = f.json("keys=a/temp&hours=6&stats=1");
  CHECK_NEAR(stats["cycle_stats"]["a/temp"]["unknown"]["avg"].as<double>(), 20, .001);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["n"].as<uint32_t>(), 3U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 60U);
  CHECK_EQ(stats["series"]["a/temp"][0][4].as<uint32_t>(), 3U);
  CHECK_EQ(stats["series"]["a/temp"][0][5].as<uint32_t>(), 2U);
  CHECK_NEAR(stats["cycle_stats"]["a/temp"]["night"]["avg"].as<double>(), 25, .001);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["night"]["n"].as<uint32_t>(), 0U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["night"]["samples"].as<uint32_t>(), 1U);
}

TEST_CASE("history: cruza dos archivos y devuelve eventos acciones con causa CSV") {
  HistoryFixture f;
  f.row(f.day - 1, 23 * 3600, "a/temp", "20");
  f.row(f.day, 3600, "a/temp", "24");
  const std::string cause = "regla:uno, \"manual\"";
  f.row(f.day - 1, 23 * 3600 + 60, "p/out", "on", LogKind::ACTION, cause);
  f.row(f.day, 3600 + 60, "p/out", "off", LogKind::EVENT, "equipo");
  f.row(f.day - 2, 0, "p/out", "on", LogKind::ACTION, "fuera");
  f.row(f.day, 7 * 3600, "p/out", "on", LogKind::ACTION, "futuro");
  f.row(f.day, 0, "p/out", "on", LogKind::STATE);
  auto doc = f.json("keys=a/temp&hours=24");
  CHECK_EQ(doc["series"]["a/temp"].size(), 2U);
  CHECK_EQ(doc["events"].size(), 2U);
  CHECK_EQ(doc["events"][0][0].as<int64_t>(), wall_at(f.day - 1, 23 * 3600 + 60).epoch_s);
  CHECK_EQ(doc["events"][0][1].as<std::string>(), std::string("p/out"));
  CHECK_EQ(doc["events"][0][2].as<std::string>(), std::string("on"));
  CHECK_EQ(doc["events"][0][3].as<std::string>(), cause);
}

TEST_CASE("history: ignora linea corrupta ts vacio valor invalido y cola incompleta") {
  HistoryFixture f;
  f.row(f.day, 0, "a/temp", "20");
  f.raw(f.day, "basura\n,cuarto,sensor,a/temp,999,\n"
               "2026-02-30 00:00:00,cuarto,sensor,a/temp,999,\n"
               "2026-09-13 25:00:00,cuarto,sensor,a/temp,999,\n");
  for (const char *value : {"NaN", "inf", "24xxx", ""}) f.row(f.day, 120, "a/temp", value);
  f.row(f.day, 60, "a/temp", "22");
  // Incluso una fila aparentemente completa sin newline puede estar a medio append.
  f.raw(f.day, "2026-09-13 00:02:00,cuarto,sensor,a/temp,999,");
  auto doc = f.json("keys=a/temp&hours=6");
  CHECK_EQ(doc["series"]["a/temp"].size(), 2U);
  CHECK_NEAR(doc["series"]["a/temp"][1][1].as<double>(), 22, .001);
}

TEST_CASE("history: claves desconocidas son arrays vacios sin ocultar claves conocidas") {
  HistoryFixture f;
  f.row(f.day, 0, "a/temp", "20");
  auto doc = f.json("keys=unknown,a/temp,unknown&hours=6");
  CHECK(doc["series"]["unknown"].is<JsonArray>());
  CHECK_EQ(doc["series"]["unknown"].size(), 0U);
  CHECK_EQ(doc["series"].size(), 2U);
  CHECK_EQ(doc["series"]["a/temp"].size(), 1U);
}

TEST_CASE("history: hours invalido responde 400") {
  HistoryFixture f;
  for (const char *hours : {"", "0", "7", "12", "169", "-6", "6x", "6.0", "99999999999999999999"})
    CHECK_EQ(f.get(std::string("keys=a/temp&hours=") + hours).status, 400);
}

TEST_CASE("history: ring reciente tiene prioridad sobre CSV sin duplicar muestras") {
  HistoryFixture f;
  f.row(f.day, 0, "a/temp", "10");
  f.row(f.day, 60, "a/temp", "999");
  f.master.room().on_sensor("a/temp", 30, 0, wall_at(f.day, 60));
  f.master.tick(wall_at(f.day, 120), 60000);
  auto doc = f.json("keys=a/temp&hours=6");
  CHECK_EQ(doc["series"]["a/temp"].size(), 2U);
  CHECK_NEAR(doc["series"]["a/temp"][0][1].as<double>(), 10, .001);
  CHECK_NEAR(doc["series"]["a/temp"][1][1].as<double>(), 30, .001);
}

TEST_CASE("history efficiency: CSV fuera del rango temporal del ring permanece y dentro conserva dedup exacto") {
  HistoryFixture f;
  f.row(f.day, 0, "a/temp", "5");
  f.row(f.day, 60, "a/temp", "999");   // duplicado exacto: gana la muestra reciente 10
  f.row(f.day, 120, "a/temp", "20");  // dentro de min/max, pero no duplicado
  f.row(f.day, 180, "a/temp", "999"); // duplicado exacto: gana la muestra reciente 30
  f.row(f.day, 240, "a/temp", "40");  // posterior al máximo del ring: sigue en CSV

  f.master.room().on_sensor("a/temp", 10, 0, wall_at(f.day, 60));
  f.master.tick(wall_at(f.day, 120), 60000);
  f.master.room().on_sensor("a/temp", 30, 60000, wall_at(f.day, 180));
  f.master.tick(wall_at(f.day, 240), 120000);

  const auto doc = f.json("keys=a/temp&hours=6");
  CHECK_EQ(doc["series"]["a/temp"].size(), 5U);
  CHECK_NEAR(doc["series"]["a/temp"][0][1].as<double>(), 5, .001);
  CHECK_NEAR(doc["series"]["a/temp"][1][1].as<double>(), 10, .001);
  CHECK_NEAR(doc["series"]["a/temp"][2][1].as<double>(), 20, .001);
  CHECK_NEAR(doc["series"]["a/temp"][3][1].as<double>(), 30, .001);
  CHECK_NEAR(doc["series"]["a/temp"][4][1].as<double>(), 40, .001);
}

TEST_CASE("history: a lo sumo 360 buckets incluye extremos y descarta fuera de rango") {
  HistoryFixture f;
  f.row(f.day - 1, 86399, "a/temp", "999");
  for (int sec = 0; sec <= 21600; sec += 30) f.row(f.day, sec, "a/temp", "20");
  f.row(f.day, 21601, "a/temp", "999");
  auto doc = f.json("keys=a/temp&hours=6");
  CHECK_EQ(doc["series"]["a/temp"].size(), 360U);
  CHECK_NEAR(doc["series"]["a/temp"][359][1].as<double>(), 20, .001);
}

TEST_CASE("history: sin hora responde 409 sin inventar fechas") {
  HistoryFixture f;
  f.now = {};
  CHECK_EQ(f.get("keys=a/temp&hours=6").status, 409);
}

TEST_CASE("formato de datos history: mezcla CSV viejo nuevo y usa offset guardado") {
  HistoryFixture f;
  f.raw(f.day, "2026-09-13 00:00:00,cuarto,sensor,a/temp,10,\n"
               "2026-09-13T00:01:00-03:00,cuarto,sensor,a/temp,20,,19,21,30\n"
               "2026-09-13T04:02:00+01:00,cuarto,sensor,a/temp,30,,29,31,12\n");
  auto doc = f.json("keys=a/temp&hours=6");
  CHECK_EQ(doc["series"]["a/temp"].size(), 3U);
  CHECK_NEAR(doc["series"]["a/temp"][2][1].as<double>(), 30, .0001);
  // Una zona actual distinta afecta sólo a las filas viejas.
  f.now.day = f.day; f.now.sec_of_day = 8 * 3600;
  doc = f.json("keys=a/temp&hours=6");
  CHECK_EQ(doc["series"]["a/temp"].size(), 2U);
  CHECK_EQ(doc["series"]["a/temp"][0][0].as<int64_t>(), wall_at(f.day, 60).epoch_s);
}

TEST_CASE("formato de datos export: nota en archivo CSV real y history tras reinicio") {
  HistoryFixture f;
  const std::string text = "agua, \"80 L\"\nsegunda línea";
  JsonDocument body; body["text"] = text; body["actor"] = "usuario";
  std::string json; serializeJson(body, json);
  CHECK_EQ(f.master.api("POST", "/cp/api/note", "", json, wall_at(f.day, 60), 60000).status, 200);
  std::ifstream file(daily_file_name(f.day, f.log.dir), std::ios::binary);
  const std::string csv((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  CHECK(csv.find(kCsvHeader) == 0);
  CHECK(csv.find(",event,note,") != std::string::npos);
  Master restarted(nullptr, &f.log, nullptr); restarted.begin();
  auto response = restarted.api("GET", "/cp/api/history", "hours=6", "", f.now, 0);
  JsonDocument history; CHECK(!deserializeJson(history, response.body));
  CHECK_EQ(history["events"].size(), 1U);
  CHECK_EQ(history["events"][0][2].as<std::string>(), text);
  CHECK_EQ(history["events"][0][3].as<std::string>(), std::string("usuario"));
}

TEST_CASE("formato de datos history: auditoria grande no se pierde al leer el archivo") {
  HistoryFixture f;
  JsonDocument event; auto changes = event["changes"].to<JsonArray>();
  for (int i = 0; i < 100; ++i) {
    auto c = changes.add<JsonObject>(); c["key"] = "rules/rules/" + std::to_string(i) + "/text";
    c["before"] = std::string(40, 'a'); c["after"] = std::string(40, 'b');
  }
  std::string text; serializeJson(event, text); CHECK(text.size() > 4096U);
  f.row(f.day, 60, "config", text, LogKind::EVENT, "config");
  auto history = f.json("hours=6");
  CHECK_EQ(history["events"].size(), 1U);
  CHECK_EQ(history["events"][0][2].as<std::string>(), text);
}

TEST_CASE("history stats: snapshot n cero no inventa cobertura") {
  HistoryFixture f;
  f.aggregate_row(f.day, 10, "a/vpd", 1.5f, 1.5f, 1.5f, 0);
  auto stats = f.json("keys=a/vpd&hours=6&stats=1");
  CHECK_NEAR(stats["cycle_stats"]["a/vpd"]["unknown"]["avg"].as<double>(), 1.5, .001);
  CHECK_EQ(stats["cycle_stats"]["a/vpd"]["unknown"]["n"].as<uint32_t>(), 0U);
  CHECK_EQ(stats["cycle_stats"]["a/vpd"]["unknown"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(stats["cycle_stats"]["a/vpd"]["unknown"]["coverage_s"].as<uint32_t>(), 0U);
  CHECK_EQ(stats["series"]["a/vpd"][0][6].as<uint32_t>(), 0U);
}

TEST_CASE("history stats: RAM conserva prioridad sobre CSV divergente") {
  HistoryFixture f;
  f.row(f.day, 0, "a/temp", "10");
  f.row(f.day, 60, "a/temp", "999");
  f.master.room().on_sensor("a/temp", 30, 0, wall_at(f.day, 60));
  f.master.tick(wall_at(f.day, 120), 60000);
  auto stats = f.json("keys=a/temp&hours=6&stats=1");
  CHECK_EQ(stats["series"]["a/temp"].size(), 2U);
  CHECK_NEAR(stats["series"]["a/temp"][1][1].as<double>(), 30, .001);
  CHECK_NEAR(stats["cycle_stats"]["a/temp"]["unknown"]["avg"].as<double>(), 20, .001);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["n"].as<uint32_t>(), 2U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["samples"].as<uint32_t>(), 2U);
}

TEST_CASE("history stats: CSV antiguo aislado no implica un minuto observado") {
  HistoryFixture f;
  f.row(f.day, 10, "a/temp", "20");
  auto stats = f.json("keys=a/temp&hours=6&stats=1");
  CHECK_NEAR(stats["cycle_stats"]["a/temp"]["unknown"]["avg"].as<double>(), 20, .001);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["n"].as<uint32_t>(), 1U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(stats["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 0U);
  CHECK_EQ(stats["series"]["a/temp"][0][6].as<uint32_t>(), 0U);
}

TEST_CASE("history window: conserva filas con offset historico dentro de la ventana") {
  HistoryFixture f;
  // Hoy a06:00 +01:00 =05:00 UTC; ayer a22:00 -03:00 =hoy01:00 UTC.
  // La fila pertenece al CSV de ayer, pero cae dentro de las ultimas seis horas.
  f.now = wall_at_offset(f.day, 6 * 3600, 3600);
  f.aggregate_row_at_offset(f.day - 1, 22 * 3600, -10800, "a/temp", 20, 18, 22, 6);
  for (const auto &query : {"keys=a/temp&hours=6", "keys=a/temp&hours=6&stats=1"}) {
    auto doc = f.json(query);
    CHECK_EQ(doc["series"]["a/temp"].size(), 1U);
    CHECK_NEAR(doc["series"]["a/temp"][0][1].as<double>(), 20, .001);
    CHECK_EQ(doc["series"]["a/temp"][0][0].as<int64_t>(), f.now.epoch_s - 4 * 3600);
  }
}

TEST_CASE("context order: conserva A-B-A tras reinicio entre dias locales") {
  HistoryFixture f;
  const auto a = wall_at_offset(f.day, 23 * 3600, -3 * 3600);
  const auto b = wall_at_offset(f.day + 1, 3 * 3600, 1 * 3600);
  CHECK_EQ(a.epoch_s, b.epoch_s);
  CHECK_EQ(f.master.api("GET", "/cp/api/state", "", "", a, 1000).status, 200);
  CHECK_EQ(f.master.api("GET", "/cp/api/state", "", "", b, 2000).status, 200);
  Master restarted(nullptr, &f.log, nullptr);
  restarted.begin();
  CHECK_EQ(restarted.api("GET", "/cp/api/state", "", "", a, 3000).status, 200);
  CHECK_EQ(restarted.api("GET", "/cp/api/state", "", "", a, 3500).status, 200);
  f.row_at_offset(f.day, 23 * 3600 + 10, -3 * 3600, "a/temp", "20");
  const auto now = wall_at_offset(f.day, 23 * 3600 + 30 * 60, -3 * 3600);
  const auto response = restarted.api("GET", "/cp/api/history",
      "keys=a/temp&hours=6&stats=1", "", now, 4000);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  CHECK_EQ(doc["contexts"].size(), 3U);
  CHECK_EQ(doc["contexts"][0]["utc_offset_s"].as<int>(), -10800);
  CHECK_EQ(doc["contexts"][1]["utc_offset_s"].as<int>(), 3600);
  CHECK_EQ(doc["contexts"][2]["utc_offset_s"].as<int>(), -10800);
  CHECK_NEAR(doc["cycle_stats"]["a/temp"]["day"]["avg"].as<double>(), 20, .001);
  CHECK(doc["cycle_stats"]["a/temp"]["night"]["avg"].isNull());
}

TEST_CASE("context order: empate legado contradictorio conserva estadistica unknown") {
  HistoryFixture f;
  Phase a = f.master.room().phases().active();
  Phase b = a;
  b.light_minutes = 12 * 60;
  f.context(f.day, 10 * 3600, static_cast<int32_t>(kOffset), a);
  f.context(f.day, 10 * 3600, static_cast<int32_t>(kOffset), b);
  f.row(f.day, 10 * 3600 + 10, "a/temp", "20");
  f.now = wall_at(f.day, 11 * 3600);
  auto doc = f.json("keys=a/temp&hours=6&stats=1");
  CHECK_NEAR(doc["cycle_stats"]["a/temp"]["unknown"]["avg"].as<double>(), 20, .001);
  CHECK(doc["cycle_stats"]["a/temp"]["day"]["avg"].isNull());
  CHECK(doc["cycle_stats"]["a/temp"]["night"]["avg"].isNull());
  CHECK(doc["contexts"][0]["ambiguous"].as<bool>());
  CHECK(doc["contexts"][1]["ambiguous"].as<bool>());
}

TEST_CASE("history: contexto empatado con muestra es unknown; segundos vecinos conservan ciclo") {
  const auto sample_sec = 10 * 3600 + 30;
  auto phase_a = default_phases().front();
  phase_a.lights_on_minute = 0;
  phase_a.light_minutes = 0;
  auto phase_b = phase_a;
  phase_b.name = "flora";
  phase_b.light_minutes = 24 * 60;

  const auto run = [&](int context_delta) {
    HistoryFixture f;
    f.now = wall_at(f.day, 12 * 3600);
    f.context(f.day, sample_sec - 2, static_cast<int32_t>(kOffset), phase_a);
    const int32_t context_sec = sample_sec + context_delta;
    if (context_delta < 0)
      f.context(f.day, context_sec, static_cast<int32_t>(kOffset), phase_b, 1);
    f.row(f.day, sample_sec, "clima/temp", "24");
    if (context_delta >= 0)
      f.context(f.day, context_sec, static_cast<int32_t>(kOffset), phase_b, 1);
    return f.json("keys=clima/temp&hours=6&stats=1");
  };

  const auto before = run(-1);
  const auto after = run(1);
  HistoryFixture f;
  f.now = wall_at(f.day, 12 * 3600);
  f.context(f.day, sample_sec - 2, static_cast<int32_t>(kOffset), phase_a);
  f.context(f.day, sample_sec, static_cast<int32_t>(kOffset), phase_a, 1);
  f.context(f.day, sample_sec, static_cast<int32_t>(kOffset), phase_a, 2);
  f.context(f.day, sample_sec, static_cast<int32_t>(kOffset), phase_b, 3);
  f.context(f.day, sample_sec, static_cast<int32_t>(kOffset), phase_a, 4);
  f.row(f.day, sample_sec, "clima/temp", "24");
  f.row(f.day, sample_sec + 1, "clima/temp", "25");
  const auto tied_response = f.get("keys=clima/temp&hours=6&stats=1");
  JsonDocument tied;
  CHECK(!deserializeJson(tied, tied_response.body));
  CHECK_EQ(before["cycle_stats"]["clima/temp"]["day"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(tied["cycle_stats"]["clima/temp"]["unknown"]["samples"].as<uint32_t>(), 1U);
  CHECK_EQ(tied["cycle_stats"]["clima/temp"]["night"]["samples"].as<uint32_t>(), 1U);
  CHECK_NEAR(tied["cycle_stats"]["clima/temp"]["unknown"]["avg"].as<double>(), 24, .001);
  CHECK_NEAR(tied["cycle_stats"]["clima/temp"]["night"]["avg"].as<double>(), 25, .001);
  CHECK_EQ(after["cycle_stats"]["clima/temp"]["night"]["samples"].as<uint32_t>(), 1U);
  CHECK_NEAR(tied["series"]["clima/temp"][0][1].as<double>(), 24.5, .001);
  CHECK_NEAR(tied["series"]["clima/temp"][0][2].as<double>(), 24, .001);
  CHECK_NEAR(tied["series"]["clima/temp"][0][3].as<double>(), 25, .001);
  CHECK_EQ(tied["series"]["clima/temp"][0][4].as<uint32_t>(), 2U);
  CHECK_EQ(tied["series"]["clima/temp"][0][5].as<uint32_t>(), 2U);
  bool boundary = false;
  for (JsonVariantConst context : tied["contexts"].as<JsonArrayConst>())
    if (context["at"].as<int64_t>() == wall_at(f.day, sample_sec).epoch_s)
      boundary = context["boundary_ambiguous"].as<bool>();
  CHECK(boundary);

  HistoryFixture redundant;
  redundant.now = wall_at(redundant.day, 12 * 3600);
  redundant.context(redundant.day, sample_sec - 2, static_cast<int32_t>(kOffset), phase_a);
  redundant.context(redundant.day, sample_sec, static_cast<int32_t>(kOffset), phase_a, 1);
  redundant.context(redundant.day, sample_sec, static_cast<int32_t>(kOffset), phase_a, 2);
  redundant.row(redundant.day, sample_sec, "clima/temp", "24");
  const auto same_state = redundant.json("keys=clima/temp&hours=6&stats=1");
  CHECK_EQ(same_state["cycle_stats"]["clima/temp"]["night"]["samples"].as<uint32_t>(), 1U);
  CHECK(same_state["contexts"][1]["boundary_ambiguous"].isNull());
}

TEST_CASE("history fixed range: inclusive bounds clamp sample_at_to and reject malformed ranges") {
  HistoryFixture f;
  f.now = wall_at(f.day, 6 * 3600);
  const int64_t from = wall_at(f.day, 100).epoch_s;
  const int64_t to = wall_at(f.day, 195).epoch_s;
  f.row(f.day, 99, "a/temp", "1");
  f.row(f.day, 100, "a/temp", "10");
  f.row(f.day, 160, "a/temp", "20");
  f.row(f.day, 195, "a/temp", "30");
  f.row(f.day, 196, "a/temp", "999");
  f.row(f.day, 195, "pump", "on", LogKind::ACTION, "manual");
  f.row(f.day, 196, "pump", "off", LogKind::ACTION, "manual");
  const auto doc = f.json("keys=a/temp&from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&stats=1");
  CHECK_EQ(doc["range_mode"].as<std::string>(), std::string("explicit-v1"));
  CHECK_EQ(doc["from"].as<int64_t>(), from);
  CHECK_EQ(doc["to"].as<int64_t>(), to);
  CHECK_EQ(doc["bucket_s"].as<int>(), 60);
  CHECK_EQ(doc["series"]["a/temp"].size(), 2U);
  CHECK_EQ(doc["series"]["a/temp"][0][0].as<int64_t>(), from);
  CHECK_NEAR(doc["series"]["a/temp"][0][1].as<double>(), 10, .001);
  CHECK_EQ(doc["series"]["a/temp"][1][0].as<int64_t>(), from + 60);
  CHECK_NEAR(doc["series"]["a/temp"][1][1].as<double>(), 25, .001);
  CHECK_EQ(doc["series"]["a/temp"][1][5].as<uint32_t>(), 2U);
  CHECK_EQ(doc["events"].size(), 1U);
  CHECK_EQ(doc["events"][0][0].as<int64_t>(), to);
  for (const auto &bad : {"from=" + std::to_string(from),
                           "to=" + std::to_string(to),
                           "from=" + std::to_string(from) + "&to=" + std::to_string(from),
                           "from=" + std::to_string(to) + "&to=" + std::to_string(from),
                           "from=9223372036854775808&to=" + std::to_string(to),
                           "from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&hours=6",
                           "from=" + std::to_string(from) + "&to=" + std::to_string(f.now.epoch_s + 1)})
    CHECK_EQ(f.get("keys=a/temp&" + bad).status, 400);
  f.now = wall_at(f.day + 8, 6 * 3600);
  CHECK_EQ(f.get("keys=a/temp&from=" + std::to_string(from) + "&to=" +
                  std::to_string(from + 7 * kSecondsPerDay + 1)).status, 400);
  const auto pre_epoch = f.json("keys=a/temp&from=-1&to=0");
  CHECK_EQ(pre_epoch["from"].as<int64_t>(), -1);
  CHECK_EQ(pre_epoch["to"].as<int64_t>(), 0);
  CHECK_EQ(pre_epoch["series"]["a/temp"].size(), 0U);
}

TEST_CASE("history stats: mixed aggregate derived and six-column CSV expose exact weight") {
  HistoryFixture f;
  f.aggregate_row(f.day, 100, "a/temp", 25, 25, 25, 4);
  f.aggregate_row(f.day, 110, "a/temp", 26, 26, 26, 0);
  f.raw(f.day, "2026-09-13 00:02:00,cuarto,sensor,a/temp,24,\n");
  const int64_t from = wall_at(f.day, 100).epoch_s;
  const int64_t to = wall_at(f.day, 130).epoch_s;
  const auto doc = f.json("keys=a/temp&from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&stats=1");
  const auto &tuple = doc["series"]["a/temp"][0];
  CHECK_EQ(tuple.size(), 9U);
  CHECK_NEAR(tuple[1].as<double>(), 25, .001);
  CHECK_NEAR(tuple[2].as<double>(), 24, .001);
  CHECK_NEAR(tuple[3].as<double>(), 26, .001);
  CHECK_EQ(tuple[4].as<uint32_t>(), 5U);
  CHECK_EQ(tuple[5].as<uint32_t>(), 3U);
  CHECK_EQ(tuple[7].as<uint32_t>(), 6U);
  CHECK_EQ(tuple[8].as<uint32_t>(), 1U);
}

TEST_CASE("history coverage: repeated out-of-order source minute clips to selection") {
  HistoryFixture f;
  f.aggregate_row(f.day, 130, "a/temp", 10, 8, 12, 2);
  f.aggregate_row(f.day, 150, "a/temp", 12, 10, 14, 2);
  f.aggregate_row(f.day, 130, "a/temp", 10, 8, 12, 2);
  const int64_t from = wall_at(f.day, 121).epoch_s;
  const int64_t to = wall_at(f.day, 179).epoch_s;
  const auto doc = f.json("keys=a/temp&from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&stats=1");
  CHECK_EQ(doc["series"]["a/temp"].size(), 1U);
  CHECK_EQ(doc["series"]["a/temp"][0][6].as<uint32_t>(), 58U);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 58U);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["day"]["coverage_s"].as<uint32_t>() +
           doc["cycle_stats"]["a/temp"]["night"]["coverage_s"].as<uint32_t>() +
           doc["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 58U);
}

TEST_CASE("coverage: unaligned range and 61-second buckets partition the selected minute union") {
  HistoryFixture f;
  f.now = wall_at(f.day, 10 * 3600);
  for (int32_t sec = 60; sec <= 21600; sec += 60)
    f.aggregate_row(f.day, sec, "a/temp", 20, 18, 22, 1);
  const int64_t from = wall_at(f.day, 1).epoch_s;
  const int64_t to = from + 21601;
  const auto doc = f.json("keys=a/temp&from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&stats=1");
  CHECK_EQ(doc["bucket_s"].as<int>(), 61);
  uint64_t bucket_coverage = 0;
  for (JsonVariantConst tuple : doc["series"]["a/temp"].as<JsonArrayConst>())
    bucket_coverage += tuple[6].as<uint32_t>();
  CHECK_EQ(bucket_coverage, 21542U);
  const uint64_t cycle_coverage = doc["cycle_stats"]["a/temp"]["day"]["coverage_s"].as<uint32_t>() +
      doc["cycle_stats"]["a/temp"]["night"]["coverage_s"].as<uint32_t>() +
      doc["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>();
  CHECK_EQ(cycle_coverage, 21542U);
}

TEST_CASE("history context: transition after to still makes crossing source minute unknown") {
  HistoryFixture f;
  f.now = wall_at(f.day, 200);
  Phase before = f.master.room().phases().active();
  Phase after = before;
  after.light_minutes = before.light_minutes == 0 ? 24 * 60 : 0;
  f.context(f.day, 0, static_cast<int32_t>(kOffset), before);
  f.aggregate_row(f.day, 80, "a/temp", 20, 18, 22, 3);
  f.context(f.day, 110, static_cast<int32_t>(kOffset), after);
  const int64_t from = wall_at(f.day, 60).epoch_s;
  const int64_t to = wall_at(f.day, 100).epoch_s;
  const auto doc = f.json("keys=a/temp&from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&stats=1");
  CHECK_EQ(doc["series"]["a/temp"].size(), 1U);
  CHECK_NEAR(doc["series"]["a/temp"][0][1].as<double>(), 20, .001);
  CHECK_NEAR(doc["series"]["a/temp"][0][2].as<double>(), 18, .001);
  CHECK_NEAR(doc["series"]["a/temp"][0][3].as<double>(), 22, .001);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["unknown"]["n"].as<uint32_t>(), 3U);
  CHECK_EQ(doc["contexts"].size(), 1U);
  CHECK_EQ(doc["contexts"][0]["at"].as<int64_t>(), wall_at(f.day, 0).epoch_s);
}

TEST_CASE("cycle coverage: mixed classifications of one source minute count once as unknown") {
  HistoryFixture f;
  f.now = wall_at(f.day, 300);
  Phase before = f.master.room().phases().active();
  before.lights_on_minute = 0;
  before.light_minutes = 24 * 60;
  Phase after = before;
  after.light_minutes = 0;
  f.context(f.day, 0, static_cast<int32_t>(kOffset), before);
  f.aggregate_row(f.day, 80, "a/temp", 20, 18, 22, 1);
  f.context(f.day, 100, static_cast<int32_t>(kOffset), after);
  f.aggregate_row(f.day, 110, "a/temp", 21, 19, 23, 1);
  const int64_t from = wall_at(f.day, 60).epoch_s;
  const int64_t to = wall_at(f.day, 179).epoch_s;
  const auto doc = f.json("keys=a/temp&from=" + std::to_string(from) + "&to=" + std::to_string(to) + "&stats=1");
  const uint64_t cycle_coverage = doc["cycle_stats"]["a/temp"]["day"]["coverage_s"].as<uint32_t>() +
      doc["cycle_stats"]["a/temp"]["night"]["coverage_s"].as<uint32_t>() +
      doc["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>();
  CHECK_EQ(doc["series"]["a/temp"][0][6].as<uint32_t>(), 60U);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(), 60U);
  CHECK_EQ(cycle_coverage, 60U);
}

TEST_CASE("selection stats retain clipped coverage in a bucket without a sample") {
  HistoryFixture f;
  f.aggregate_row(f.day, 60, "a/temp", 12, 10, 14, 4);
  const int64_t from=wall_at(f.day,5).epoch_s,to=wall_at(f.day,125).epoch_s;
  const auto doc=f.json("keys=a/temp&from="+std::to_string(from)+"&to="+std::to_string(to)+"&stats=1");
  CHECK_EQ(doc["series"]["a/temp"].size(),1U);
  CHECK_EQ(doc["series"]["a/temp"][0][6].as<uint32_t>(),5U);
  const auto &summary=doc["selection_stats"]["a/temp"];
  CHECK_NEAR(summary["avg"].as<double>(),12,.001);
  CHECK_NEAR(summary["min"].as<double>(),10,.001);
  CHECK_NEAR(summary["max"].as<double>(),14,.001);
  CHECK_EQ(summary["n"].as<uint32_t>(),4U);
  CHECK_EQ(summary["samples"].as<uint32_t>(),1U);
  CHECK_EQ(summary["coverage_s"].as<uint32_t>(),60U);
  CHECK_EQ(summary["weight"].as<uint32_t>(),4U);
  CHECK_EQ(summary["derived_samples"].as<uint32_t>(),0U);
  CHECK_EQ(doc["cycle_stats"]["a/temp"]["unknown"]["coverage_s"].as<uint32_t>(),60U);
}
