// T54 «Regué»: el riego a mano queda como evento `riego` en el CSV y en el historial; no toca bombas ni programas.
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
struct MemLog : DataLog {
  std::vector<LogRecord> records;
  bool ok{true};
  void append(const LogRecord &record) override { records.push_back(record); }
  bool ready() const override { return ok; }
  LogRecord last(const std::string &id) const {
    for (auto r = records.rbegin(); r != records.rend(); ++r)
      if (r->kind == LogKind::EVENT && r->id == id) return *r;
    return {};
  }
  size_t count(LogKind kind, const std::string &id) const {
    size_t n = 0;
    for (const auto &r : records) n += (r.kind == kind && r.id == id) ? 1 : 0;
    return n;
  }
};
}  // namespace

TEST_CASE("registro de riego a mano: anota el evento riego con litros y hora, sin tocar el riego") {
  MemLog log;
  Master m(nullptr, &log, nullptr);
  m.begin();
  const WallTime now = at(12, 0, 0, 5);
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/hand", "", R"({})", now, 0).status, 200);
  CHECK_EQ(log.count(LogKind::EVENT, "riego"), 1U);
  CHECK_EQ(log.last("riego").value, std::string("a mano"));
  CHECK_EQ(log.last("riego").epoch_s, now.epoch_s);
  // Con litros y una hora de hace 90 min: la marca de tiempo es la de esa hora, no la de ahora.
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/hand", "", R"({"liters":2.5,"ago_min":90})", now, 0).status, 200);
  const LogRecord r = log.last("riego");
  CHECK_EQ(r.value, std::string("a mano 2.5 L"));
  CHECK_EQ(r.epoch_s, now.epoch_s - 90 * 60);
  CHECK_EQ(r.sec_of_day, 10 * 3600 + 30 * 60);
  CHECK_EQ(r.day, 5);
  // Cruza la medianoche: cae en el día anterior.
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/hand", "", R"({"ago_min":780})", now, 0).status, 200);
  CHECK_EQ(log.records.back().day, 4);
  CHECK_EQ(log.records.back().sec_of_day, 23 * 3600);
  // Es un registro: ninguna orden a equipos ni cola de riego.
  CHECK_EQ(log.count(LogKind::ACTION, "riego"), 0U);
  CHECK(!m.room().irrigation().running());
  CHECK_EQ(m.room().irrigation().queued(), 0U);
}

TEST_CASE("registro de riego a mano: rangos inválidos dan 400 y sin hora o sin disco no se inventa nada") {
  MemLog log;
  Master m(nullptr, &log, nullptr);
  m.begin();
  const WallTime now = at(12, 0, 0, 5);
  const auto post = [&](const char *body, const WallTime &w) {
    return m.api("POST", "/cp/api/irrigation/hand", "", body, w, 0).status;
  };
  CHECK_EQ(post(R"({"liters":0})", now), 400);
  CHECK_EQ(post(R"({"liters":-3})", now), 400);
  CHECK_EQ(post(R"({"liters":20000})", now), 400);
  CHECK_EQ(post(R"({"liters":"mucho"})", now), 400);
  CHECK_EQ(post(R"({"ago_min":-1})", now), 400);
  CHECK_EQ(post(R"({"ago_min":2881})", now), 400);
  CHECK_EQ(post(R"({"ago_min":1.5})", now), 400);
  CHECK_EQ(post(R"({"ago_min":2880})", now), 200);
  const size_t before = log.records.size();
  CHECK_EQ(post(R"({})", WallTime{}), 409);
  log.ok = false;
  CHECK_EQ(post(R"({})", now), 503);
  CHECK_EQ(log.records.size(), before);
}
