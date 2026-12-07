// El contexto de análisis recupera sus empates del CSV una sola vez: releer varios días de CSV en cada contexto
// (medianoche, cada guardado de config) tenía el tick, la API y el ping del master de PC esperando el disco.
#include <map>
#include <ArduinoJson.h>
#include "datalog.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "profile.h"

using namespace cp;

namespace {
constexpr int64_t kOffset = -3 * 3600;
WallTime wall(int32_t day, int32_t sec) { return {true, int64_t(day) * 86400 + sec - kOffset, sec, day}; }
struct Disco : DataLog {
  std::map<int32_t, std::vector<std::string>> rows;
  uint32_t reads{0};
  void append(const LogRecord &r) override { rows[r.day].push_back(csv_line(r, "cuarto")); }
  bool read_day(int32_t day, const ReadCallback &cb) override {
    ++reads;
    for (const auto &row : rows[day]) cb(row);
    return true;
  }
  // Un analysis_context guardado por un arranque anterior.
  void contexto(const WallTime &t, uint64_t seq) {
    JsonDocument v;
    v["v"] = 1;
    v["utc_offset_s"] = kOffset;
    v["seq"] = seq;
    LogRecord r;
    r.time_valid = true; r.epoch_s = t.epoch_s; r.day = t.day; r.sec_of_day = t.sec_of_day;
    r.kind = LogKind::EVENT; r.id = "analysis_context";
    serializeJson(v, r.value);
    append(r);
  }
  std::vector<uint64_t> seqs(const WallTime &t) const {
    std::vector<uint64_t> out;
    const auto it = rows.find(t.day);
    if (it == rows.end()) return out;
    for (const auto &line : it->second) {
      LogRecord r;
      if (!read_csv_record(line, kOffset, r) || r.id != "analysis_context" || r.epoch_s != t.epoch_s) continue;
      JsonDocument d;
      if (!deserializeJson(d, r.value)) out.push_back(d["seq"].as<uint64_t>());
    }
    return out;
  }
};
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
}  // namespace

TEST_CASE("contexto: con la precarga, los contextos siguientes no releen el CSV") {
  const int32_t day = days_from_civil(2026, 11, 17);
  Disco disco;
  MemStore store;
  Master m(&store, &disco, nullptr);
  m.begin();
  m.preload_analysis_context(wall(day, 12 * 3600));
  const uint32_t leidas = disco.reads;
  CHECK_EQ(leidas, 5U);  // dos días antes, el día y dos después: una vez
  m.tick(wall(day, 12 * 3600), 1000);
  // El primer tick con hora recarga además el historial de avisos (ayer y hoy); de ahí en más no se relee nada.
  const uint32_t tras_arranque = disco.reads;
  CHECK_EQ(tras_arranque, leidas + 2U);
  // Cambia la fase activa (otro contexto), y pasa la medianoche (otro más).
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora"})", wall(day, 12 * 3600 + 5), 6000).status, 200);
  m.tick(wall(day, 23 * 3600 + 3599), 2000000);
  m.tick(wall(day + 1, 1), 2002000);
  CHECK_EQ(disco.reads, tras_arranque);
  // Y se emitieron: hay un contexto con la fase nueva y otro del día siguiente.
  CHECK_EQ(disco.seqs(wall(day, 12 * 3600 + 5)).size(), 1U);
  CHECK_EQ(disco.seqs(wall(day + 1, 1)).size(), 1U);
}

TEST_CASE("contexto: sin precarga lee una sola vez, al primer contexto con hora") {
  const int32_t day = days_from_civil(2026, 11, 17);
  Disco disco;
  MemStore store;
  Master m(&store, &disco, nullptr);
  m.begin();
  m.tick(wall(day, 12 * 3600), 1000);
  CHECK_EQ(disco.reads, 7U);  // 5 del contexto de análisis + ayer y hoy del historial de avisos
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora"})", wall(day, 12 * 3600 + 5), 6000).status, 200);
  m.tick(wall(day + 1, 1), 2002000);
  CHECK_EQ(disco.reads, 7U);
}

TEST_CASE("contexto: el seq sigue al guardado por un arranque anterior en el mismo segundo") {
  const int32_t day = days_from_civil(2026, 11, 17);
  const WallTime t = wall(day, 12 * 3600);
  Disco disco;
  disco.contexto(t, 7);
  MemStore store;
  Master m(&store, &disco, nullptr);
  m.begin();
  m.preload_analysis_context(t);
  m.tick(t, 1000);
  const auto seqs = disco.seqs(t);
  CHECK_EQ(seqs.size(), 2U);
  CHECK(seqs.size() == 2U && seqs[1] == 8U);
}
