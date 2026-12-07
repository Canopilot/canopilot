// La preparación por zona sale de GET /cp/api/irrigation/zones (no de /state, que sondea Estado): una zona no
//    está lista si el equipo de la válvula no contesta, y una válvula cuyo enlace ya no existe falta como «valve». Las
//    zonas con programa son las del programa efectivo (el de la fase, si hay programas por fase).
// today[] tiene tope.
// El id de corrida no se repite tras un reinicio en el mismo minuto, ni en un reintento del mismo turno.
#include <map>
#include <set>
#include <string>
#include <ArduinoJson.h>
#include "datalog.h"
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "irrigation.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;

// El harness no trae REQUIRE: corta el caso tras el CHECK fallido.
#define RC_REQUIRE(e) do { CHECK(e); if (!(e)) return; } while (0)
#define RC_REQUIRE_EQ(a, b) do { CHECK_EQ(a, b); if (!((a) == (b))) return; } while (0)

namespace {
constexpr int32_t kRcDay = 20400;
WallTime rc_at(int32_t hh, int32_t mm, int32_t ss = 0) {
  const int32_t sec = hh * 3600 + mm * 60 + ss;
  return {true, int64_t(kRcDay) * 86400 + sec + 3 * 3600, sec, kRcDay};
}
JsonDocument rc_get(Master &m, const std::string &path, uint32_t ms) {
  JsonDocument d;
  const ApiResponse r = m.api("GET", path, "", "", rc_at(10, 0), ms);
  CHECK_EQ(r.status, 200);
  deserializeJson(d, r.body);
  return d;
}
JsonObjectConst rc_zone(const JsonDocument &d, int n) {
  for (JsonObjectConst z : d["zones"].as<JsonArrayConst>())
    if (z["zone"].as<int>() == n) return z;
  return JsonObjectConst();
}
std::string rc_missing(JsonObjectConst z) {
  std::string out;
  for (JsonVariantConst m : z["missing"].as<JsonArrayConst>()) out += std::string(out.empty() ? "" : ",") + m.as<const char *>();
  return out;
}
void rc_confirm(Master &m, const WallTime &t) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
                 {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
                 {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
                 {"entity":"switch/Zona 2","key":"riego1/zona2","role":"zona2"}]})",
                 t, 0).status, 200);
}
struct RcDisco : DataLog {
  std::map<int32_t, std::vector<std::string>> rows;
  void append(const LogRecord &r) override { rows[r.day].push_back(csv_line(r, "cuarto")); }
  bool read_day(int32_t day, const ReadCallback &cb) override {
    for (const auto &row : rows[day]) cb(row);
    return true;
  }
  bool ready() const override { return true; }
};
struct RcStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
std::vector<uint32_t> rc_ids(Master &m, const WallTime &t, uint32_t ms) {
  JsonDocument s;
  deserializeJson(s, m.api("GET", "/cp/api/state", "", "", t, ms).body);
  std::vector<uint32_t> out;
  const JsonArrayConst today = s["irrigation"]["today"].as<JsonArrayConst>();
  for (JsonVariantConst r : today) out.push_back(r["id"].as<uint32_t>());
  return out;
}
}  // namespace

TEST_CASE("riego: la preparación por zona sale de /irrigation/zones y no viaja en /state") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  rc_confirm(m, rc_at(10, 0));
  JsonDocument s;
  deserializeJson(s, m.api("GET", "/cp/api/state", "", "", rc_at(10, 0), 100).body);
  CHECK(s["irrigation"]["zones"].isUnbound());
  CHECK(s["irrigation"]["pump"].isUnbound());
  const JsonDocument z = rc_get(m, "/cp/api/irrigation/zones", 200);
  CHECK_EQ(std::string(z["pump"] | ""), "riego1/bomba");
  CHECK(z["pressure_switch"].is<bool>());
  CHECK(!rc_zone(z, 1).isNull());
}

TEST_CASE("riego: una zona con el equipo callado no está lista, y una válvula huérfana falta como válvula") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  rc_confirm(m, rc_at(10, 0));
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":90,"min_value":"0","max_value":"604800"})", ""}, rc_at(10, 0), 1000);
  JsonDocument z = rc_get(m, "/cp/api/irrigation/zones", 1100);
  CHECK_EQ(rc_missing(rc_zone(z, 1)), "");
  CHECK(rc_zone(z, 1)["ready"].as<bool>());
  // Pasado signal_max_age_s (180 s) sin noticias el equipo no contesta: la zona no está lista.
  z = rc_get(m, "/cp/api/irrigation/zones", 1100 + 200000);
  CHECK_EQ(rc_missing(rc_zone(z, 1)), "device_silent");
  CHECK(!rc_zone(z, 1)["ready"].as<bool>());
  // Una válvula configurada cuyo enlace ya no existe: falta la válvula, no el máximo.
  RoomConfig cfg = m.room().config();
  cfg.irrigation.zone_valves = {"riego1/zona1", "fantasma/zona2"};
  m.room().configure(cfg);
  z = rc_get(m, "/cp/api/irrigation/zones", 1200);
  JsonObjectConst z2 = rc_zone(z, 2);
  CHECK(!z2.isNull());
  CHECK(z2["device"].isNull());
  CHECK_EQ(rc_missing(z2), "valve");
}

TEST_CASE("riego: con programas por fase, las zonas con programa son las del programa de la fase") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  rc_confirm(m, rc_at(10, 0));
  const JsonDocument st = rc_get(m, "/cp/api/state", 100);
  const std::string fase = st["phase"] | "";
  RC_REQUIRE(!fase.empty());
  const std::string prog = std::string(R"({"zones":[{"zone":1,"enabled":false,"unit":"s","flow_ml_min":0,"blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}],)") +
      R"("programs_by_phase":true,"phase_programs":{")" + fase +
      R"(":{"zones":[{"zone":4,"enabled":true,"unit":"s","blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}]}}})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, rc_at(10, 0), 0).status, 200);
  const JsonDocument z = rc_get(m, "/cp/api/irrigation/zones", 200);
  JsonObjectConst z4 = rc_zone(z, 4);
  CHECK(!z4.isNull());  // la zona 4 sólo tiene programa en la fase activa
  CHECK_EQ(rc_missing(z4), "valve");
}

TEST_CASE("riego: today[] publica como mucho las últimas 48 corridas") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  rc_confirm(m, rc_at(10, 0));
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})", rc_at(10, 0), 0).status, 200);
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,"blocks":[)"
      R"({"count":48,"amount":1,"start_min":0,"every_min":1},{"count":48,"amount":1,"start_min":48,"every_min":1}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, rc_at(10, 0), 0).status, 200);
  std::vector<std::pair<int, uint32_t>> started;
  for (uint32_t minute = 0; minute < 1440U; ++minute) started.emplace_back(1, minute);
  m.room().restore_program_runs(rc_at(23, 0), started);
  CHECK_EQ(m.room().irrigation().runs().size(), 96U);
  const JsonDocument s = rc_get(m, "/cp/api/state", 100);
  CHECK_EQ(s["irrigation"]["today"].size(), 48U);
}

TEST_CASE("riego id: una manual del mismo minuto después de reiniciar no repite el id") {
  RcDisco disco;
  RcStore store;
  Master a(&store, &disco, nullptr);
  a.begin();
  rc_confirm(a, rc_at(10, 0));
  a.tick(rc_at(10, 0), 100);
  CHECK_EQ(a.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", rc_at(10, 0, 1), 200).status, 200);
  a.tick(rc_at(10, 0, 2), 300);
  const std::vector<uint32_t> antes = rc_ids(a, rc_at(10, 0, 3), 400);
  RC_REQUIRE_EQ(antes.size(), 1U);

  Master b(&store, &disco, nullptr);  // reinicio dentro del mismo minuto
  b.begin();
  b.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);  // ya confirmado en el store
  b.tick(rc_at(10, 0, 30), 100);
  CHECK_EQ(b.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", rc_at(10, 0, 31), 200).status, 200);
  b.tick(rc_at(10, 0, 32), 300);
  const std::vector<uint32_t> despues = rc_ids(b, rc_at(10, 0, 33), 400);
  RC_REQUIRE(!despues.empty());
  for (uint32_t id : despues) CHECK(id != antes[0]);
}

TEST_CASE("riego id: el reintento de un turno lleva un id propio") {
  Irrigation irrigation(cptest::irrigation_room().irrigation);
  Arbiter arbiter;
  const std::string slot = "prog:z1:600";
  irrigation.restore_run(1, 30000, slot, "10:00", run_uid(kRcDay, 600, 1));
  CHECK(irrigation.request(1, 30000, Owner::RULE, "programa", slot, kRcDay));
  irrigation.tick(0, arbiter);
  RC_REQUIRE_EQ(irrigation.runs().size(), 2U);
  irrigation.stamp_runs("10:05", static_cast<uint32_t>(kRcDay) * 1440U + 605U);
  CHECK(irrigation.runs()[0].uid != irrigation.runs()[1].uid);
  CHECK(irrigation.runs()[1].uid != 0U);
}
