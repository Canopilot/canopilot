// El id de una corrida (irrigation.today[].id) no se repite entre reinicios y una corrida
// restaurada conserva el suyo. Sale de la hora de arranque, sin persistencia: así la web no confunde una corrida
// vieja con la que acaba de pedir cuando el master reinicia en el medio.
#include <map>
#include <set>
#include <ArduinoJson.h>
#include "datalog.h"
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
constexpr int32_t kDay = 20400;
WallTime at(int32_t hh, int32_t mm, int32_t ss = 0, int32_t day = kDay) {
  const int32_t sec = hh * 3600 + mm * 60 + ss;
  return {true, int64_t(day) * 86400 + sec + 3 * 3600, sec, day};
}
struct Disco : DataLog {
  std::map<int32_t, std::vector<std::string>> rows;
  void append(const LogRecord &r) override { rows[r.day].push_back(csv_line(r, "cuarto")); }
  bool read_day(int32_t day, const ReadCallback &cb) override {
    for (const auto &row : rows[day]) cb(row);
    return true;
  }
  bool ready() const override { return true; }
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
JsonDocument json(const std::string &s) {
  JsonDocument d;
  CHECK(!deserializeJson(d, s));
  return d;
}
void confirm_riego(Master &m, const WallTime &t) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
        {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
        {"entity":"switch/Zona 2","key":"riego1/zona2","role":"zona2"}]})",
        t, 0);
}
std::vector<uint32_t> ids(Master &m, const WallTime &t, uint32_t ms) {
  const JsonDocument s = json(m.api("GET", "/cp/api/state", "", "", t, ms).body);
  std::vector<uint32_t> out;
  for (JsonVariantConst r : s["irrigation"]["today"].as<JsonArrayConst>()) out.push_back(r["id"].as<uint32_t>());
  return out;
}
}  // namespace

TEST_CASE("riego id: una corrida manual después de reiniciar no repite el id de la de antes") {
  Disco disco;
  MemStore store;
  Master a(&store, &disco, nullptr);
  a.begin();
  confirm_riego(a, at(10, 0));
  a.tick(at(10, 0), 100);
  CHECK_EQ(a.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0, 1), 200).status, 200);
  a.tick(at(10, 0, 2), 300);
  const std::vector<uint32_t> antes = ids(a, at(10, 0, 3), 400);
  CHECK_EQ(antes.size(), 1U);
  if (antes.size() != 1U) return;
  CHECK(antes[0] > 0U);

  Master b(&store, &disco, nullptr);  // «reinicio»: mismo store, RAM nueva
  b.begin();
  confirm_riego(b, at(10, 5));
  b.tick(at(10, 5), 100);
  CHECK_EQ(b.api("POST", "/cp/api/irrigate", "", R"({"zone":2,"seconds":60})", at(10, 5, 1), 200).status, 200);
  b.tick(at(10, 5, 2), 300);
  const std::vector<uint32_t> despues = ids(b, at(10, 5, 3), 400);
  CHECK(!despues.empty());
  for (uint32_t id : despues) CHECK(id != antes[0]);
}

TEST_CASE("riego id: la corrida de programa restaurada tras el reinicio conserva su id") {
  Disco disco;
  MemStore store;
  Master a(&store, &disco, nullptr);
  a.begin();
  confirm_riego(a, at(10, 0));
  CHECK_EQ(a.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})", at(10, 0), 0).status, 200);
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":4,"amount":30,"start_min":300,"every_min":180}]}]})";
  CHECK_EQ(a.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0), 0).status, 200);
  a.tick(at(11, 0), 1000);
  a.tick(at(11, 0, 1), 2000);
  const std::vector<uint32_t> antes = ids(a, at(11, 0, 2), 2500);
  CHECK_EQ(antes.size(), 1U);
  if (antes.size() != 1U) return;
  CHECK(antes[0] > 0U);

  Master b(&store, &disco, nullptr);
  b.begin();
  b.tick(at(12, 0), 1000);
  const std::vector<uint32_t> despues = ids(b, at(12, 0, 1), 2000);
  CHECK_EQ(despues.size(), 1U);
  if (despues.size() == 1U) CHECK_EQ(despues[0], antes[0]);
}
