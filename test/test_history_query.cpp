#include <fstream>
#include <iterator>
#include <map>

#include "harness.h"
#include "history_query.h"
#include "master.h"
#include "profile.h"

using namespace cp;
namespace {
struct QueryLog : DataLog {
  std::map<int32_t, std::vector<std::string>> days;
  std::function<void()> on_read;
  bool unavailable{false};
  bool discard_appends{false};
  void append(const LogRecord &record) override { if (!discard_appends) days[record.day].push_back(csv_line(record, "cuarto")); }
  bool read_day(int32_t day, const ReadCallback &read) override {
    if (on_read) { auto mutate = std::move(on_read); on_read = {}; mutate(); }
    if (unavailable) return false;
    const auto it = days.find(day);
    if (it == days.end()) return false;
    for (const auto &line : it->second) read(line);
    return true;
  }
};
struct QueryFixture {
  QueryLog log;
  Master master{nullptr, &log, nullptr};
  int32_t day{days_from_civil(2026, 9, 13)};
  WallTime now{wall(day, 6 * 3600)};
  static WallTime wall(int32_t day, int sec) {
    return {true, static_cast<int64_t>(day) * 86400 + sec + 10800, sec, day};
  }
  QueryFixture() {
    master.begin();
    for (int ago : {6, 3, 1, 0}) {
      auto w = wall(day - ago, ago ? 23 * 3600 : 60);
      log.append({true, w.epoch_s, w.day, w.sec_of_day, 0, LogKind::SENSOR, "a/temp", "19", ""});
      log.append({true, w.epoch_s + 60, w.day, w.sec_of_day + 60, 0, LogKind::ACTION, "p/out", "on", "regla, \"uno\""});
      log.append({true, w.epoch_s + 120, w.day, w.sec_of_day + 120, 0, LogKind::STATE, "p/out", "off", "equipo"});
    }
    log.days[day].push_back("basura");
    auto w = wall(day, 60);
    master.room().on_sensor("a/temp", 30, 0, w);
    master.tick(wall(day, 120), 60000);
    master.room().on_sensor("a/rh", 55, 60000, wall(day, 180));
    master.tick(wall(day, 240), 120000);
    CHECK_EQ(master.api("POST", "/cp/api/note", "", R"({"text":"agua, \"80 L\"\nsegunda línea","actor":"usuario"})",
                        wall(day, 300), 180000).status, 200);
  }
  ApiResponse get(const std::string &query, const WallTime &time) {
    return master.api("GET", "/cp/api/history", query, "", time, 180000);
  }
};
}

TEST_CASE("history query: Master congela muestras antes de iniciar lecturas") {
  QueryFixture f;
  const std::string query = "hours=6&keys=a/temp,a/rh&stats=1&observed=1";
  const auto expected = f.get(query, f.now);
  // El lector produce una entrada viva mientras se consulta: esa entrada pertenece a la siguiente consulta.
  f.log.on_read = [&] {
    // Mutación deliberada de la fuente RAM; el CSV permanece fijo.
    const_cast<ChartRing &>(f.master.chart()).add("a/temp", f.now.epoch_s - 60, 88, 88, 88, 1);
    f.log.discard_appends = true;
    CHECK_EQ(f.master.api("POST", "/cp/api/note", "", R"({"text":"nota posterior"})", f.now, 180000).status, 200);
    f.log.discard_appends = false;
  };
  const auto during_read = f.get(query, f.now);
  CHECK_EQ(during_read.status, expected.status);
  CHECK_EQ(during_read.content_type, expected.content_type);
  CHECK_EQ(during_read.body, expected.body);
  CHECK(f.get(query, f.now).body != expected.body);
}

TEST_CASE("history query: fixtures conservan JSON HTTP y orden previos a la extraccion") {
  QueryFixture f;
  std::vector<std::string> queries{
    "hours=6&keys=a/temp,a/rh,missing,a/temp", "hours=24&keys=a/temp&observed=1",
    "hours=168&keys=a/temp,a/rh&stats=1&observed=1", "hours=6&stats=0",
    "from=" + std::to_string(f.now.epoch_s - 3 * 86400) + "&to=" + std::to_string(f.now.epoch_s - 1) +
      "&keys=a/temp,a/rh&stats=1&observed=1",
    "hours=12", "hours=6&keys=a/temp,", "hours=6&stats=wat", "from=1", "hours=6&from=1&to=2",
    "from=2&to=1", "from=0&to=" + std::to_string(f.now.epoch_s),
    "hours=6&keys=" + std::string(129, 'x'), "hours=6&keys=1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17"
  };
  JsonDocument actual;
  auto cases = actual.to<JsonArray>();
  for (const auto &query : queries) {
    auto response = f.get(query, f.now);
    auto saved = cases.add<JsonObject>();
    saved["query"] = query; saved["status"] = response.status;
    saved["content_type"] = response.content_type; saved["body"] = response.body;
  }
  for (bool invalid_time : {true, false}) {
    f.log.unavailable = !invalid_time;
    const auto response = f.get("hours=6&keys=a/temp&stats=1", invalid_time ? WallTime{} : f.now);
    auto saved = cases.add<JsonObject>();
    saved["query"] = invalid_time ? "invalid-time" : "unavailable-storage";
    saved["status"] = response.status; saved["content_type"] = response.content_type; saved["body"] = response.body;
  }
  std::string serialized; serializeJson(actual, serialized);
  // Fixture capturado con Master::history_data_ antes de la extracción (29925e7).
  std::ifstream in("test/fixtures/history-query-baseline.json");
  CHECK(in.good());
  const std::string expected((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  CHECK_EQ(serialized, expected);
}

TEST_CASE("history query: contexto copiado sobrevive a sus fuentes y se puede reutilizar") {
  HistoryQueryContext detached;
  ApiResponse expected;
  {
    HistoryQueryContext source;
    source.parameters = "hours=6&keys=a/temp,missing&stats=1&observed=1";
    source.wall = QueryFixture::wall(days_from_civil(2026, 9, 13), 6 * 3600);
    source.recent_series["a/temp"].push_back({source.wall.epoch_s - 120, 25, 20, 30, 4});
    LogRecord action;
    action.time_valid = true; action.epoch_s = source.wall.epoch_s - 60;
    action.kind = LogKind::ACTION; action.id = "p/out"; action.value = "on"; action.cause = "manual";
    source.recent_events.push_back(action);
    action.kind = LogKind::EVENT; action.id = "note"; action.value = "agua";
    source.recent_events.push_back(action);
    action.kind = LogKind::STATE; action.id = "p/out"; action.value = "off";
    source.recent_observed.push_back(action);
    expected = query_history(source, {});
    detached = source;
    source.parameters = "hours=12";
    source.wall = {};
    source.metadata.chart_samples = 1;
    source.recent_series.clear(); source.recent_events.clear(); source.recent_observed.clear();
  }
  for (int repeat = 0; repeat < 2; ++repeat) {
    const auto actual = query_history(detached, {});
    CHECK_EQ(actual.status, 200);
    CHECK_EQ(actual.body, expected.body);
    CHECK_EQ(actual.content_type, expected.content_type);
  }
  JsonDocument doc; CHECK(!deserializeJson(doc, expected.body));
  CHECK_EQ(doc["bucket_s"].as<int>(), 60);
  CHECK_EQ(doc["series"]["a/temp"].size(), 1U);
  CHECK_NEAR(doc["selection_stats"]["a/temp"]["avg"].as<double>(), 25, .001);
  CHECK_EQ(doc["events"].size(), 3U);
  CHECK_EQ(doc["events"][0][4].as<std::string>(), std::string("command"));
  CHECK_EQ(doc["events"][1][4].as<std::string>(), std::string("event"));
  CHECK_EQ(doc["events"][2][4].as<std::string>(), std::string("observed"));
  detached.parameters = "hours=6&keys=a/temp";
  const auto legacy = query_history(detached, {});
  CHECK(!deserializeJson(doc, legacy.body));
  CHECK_EQ(doc["events"].size(), 2U);
  CHECK_EQ(doc["series"]["a/temp"][0].size(), 2U);
}

TEST_CASE("history query: preparacion PC conserva respuestas y no lee el backend") {
  QueryFixture legacy, host;
  const std::vector<std::string> queries{
    "hours=6&keys=a/temp,a/rh&stats=1&observed=1", "hours=168&keys=a/temp",
    "from=1", "hours=12", "keys=", "hours=&keys=a/temp", "hours=6&stats=wat",
    "from=" + std::to_string(host.now.epoch_s - 86400) + "&to=" + std::to_string(host.now.epoch_s) + "&keys=a/temp"
  };
  for (const auto &query : queries) {
    bool read = false;
    host.log.on_read = [&] { read = true; };
    auto context = host.master.prepare_history(query, host.now, 180000);
    CHECK(context.has_value()); CHECK(!read);
    const auto expected = legacy.get(query, legacy.now);
    const auto response = query_history(*context, [&](int32_t day, const DataLog::ReadCallback &callback) {
      return host.log.read_day(day, callback);
    });
    CHECK_EQ(response.status, expected.status); CHECK_EQ(response.body, expected.body);
    CHECK_EQ(response.content_type, expected.content_type);
    host.log.on_read = {};
  }
  for (const char *query : {"", "limit=12&key=a/temp", "observed=1&stats=1"})
    CHECK(!host.master.prepare_history(query, host.now, 180000).has_value());
}

TEST_CASE("history query: dia ausente y lectura fallida conservan respuesta API parcial") {
  HistoryQueryContext context;
  context.parameters = "hours=6&keys=a/temp&stats=1";
  context.wall = QueryFixture::wall(cp::days_from_civil(2026, 10, 31), 6 * 3600);
  const auto absent = query_history(context, [](int32_t, const DataLog::ReadCallback &) { return false; });
  CHECK_EQ(absent.status, 200);
  CHECK_EQ(absent.body, query_history(context, {}).body);
  auto read = [&](bool ok) {
    return query_history(context, [&](int32_t day, const DataLog::ReadCallback &callback) {
      if (day == context.wall.day) callback(csv_line({true, context.wall.epoch_s - 60, day,
          context.wall.sec_of_day - 60, 0, LogKind::SENSOR, "a/temp", "24", ""}, "cuarto"));
      return ok;
    });
  };
  const auto failed = read(false), complete = read(true);
  CHECK_EQ(failed.status, complete.status); CHECK_EQ(failed.content_type, complete.content_type);
  CHECK_EQ(failed.body, complete.body);
}
