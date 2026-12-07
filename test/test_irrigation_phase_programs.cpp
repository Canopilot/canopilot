#include <ArduinoJson.h>
#include <map>
#include "configured_store.h"
#include "harness.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;
namespace {
struct PhaseProgramStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key]; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
const char *path = "/cp/api/irrigation/programs";
JsonDocument programs(Master &m) {
  JsonDocument doc; CHECK(!deserializeJson(doc, m.api("GET", path, "", "", cptest::at(12, 0), 1000).body));
  return doc;
}
std::string dump(const JsonDocument &doc) { std::string out; serializeJson(doc, out); return out; }
int post(Master &m, const std::string &body) { return m.api("POST", path, "", body, cptest::at(12, 0), 1000).status; }
JsonDocument configured(Master &m) {
  auto doc = programs(m);
  doc["programs_by_phase"] = true;
  doc["zones"][0]["prime_s"] = 17;
  doc["zones"][0]["flow_ml_min"] = 60;
  doc["phase_programs"]["flora"]["zones"] = doc["zones"];
  auto zone = doc["phase_programs"]["flora"]["zones"][0];
  zone["enabled"] = true; zone["unit"] = "ml";
  zone["blocks"][0]["amount"] = 100;
  return doc;
}
}

TEST_CASE("programa por fase: API default persistencia y updates parciales conservan propios") {
  PhaseProgramStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK(!programs(m)["programs_by_phase"].as<bool>());
  CHECK_EQ(programs(m)["phase_programs"].size(), 0U);
  CHECK_EQ(post(m, dump(configured(m))), 200);
  const auto saved = programs(m);
  CHECK(saved["phase_programs"]["flora"]["zones"][0]["prime_s"].isUnbound());
  CHECK_EQ(post(m, R"({"programs_by_phase":false})"), 200);
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})", cptest::at(12, 0), 2000).status, 200);
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  auto out = programs(reboot);
  CHECK(!out["programs_by_phase"].as<bool>());
  CHECK_EQ(out["phase_programs"]["flora"]["zones"][0]["blocks"][0]["amount"].as<int>(), 100);
  CHECK_EQ(out["zones"][0]["prime_s"].as<int>(), 17);
  out.remove("programs_by_phase"); out.remove("phase_programs");
  CHECK_EQ(post(reboot, dump(out)), 200);
  CHECK_EQ(programs(reboot)["phase_programs"].size(), 1U);
}

TEST_CASE("programa por fase: API rechaza invalido atomicamente incluido cebado general y mapa") {
  PhaseProgramStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, dump(configured(m))), 200);
  const std::string before = dump(programs(m)); const auto disk = store.data;
  for (int bad = 0; bad < 8; ++bad) {
    auto doc = programs(m);
    doc["programs_by_phase"] = false; doc["zones"][0]["prime_s"] = 999;
    if (bad == 0) doc["programs_by_phase"] = "true";
    if (bad == 1) doc["programs_by_phase"] = nullptr;
    if (bad == 2) doc["phase_programs"] = nullptr;
    if (bad == 3) doc["phase_programs"].to<JsonArray>();
    if (bad == 4) doc["phase_programs"]["flora"]["zones"][0]["blocks"][0]["count"] = 0;
    if (bad == 5) doc["phase_programs"]["flora"]["zones"][0]["zone"] = 9;
    if (bad == 6) doc["phase_programs"]["flora"].remove("zones");
    if (bad == 7) doc["zones"][0]["flow_ml_min"] = 0;
    CHECK_EQ(post(m, dump(doc)), 400);
    CHECK_EQ(dump(programs(m)), before);
    CHECK(store.data == disk);
  }
}

TEST_CASE("programa por fase: recalibrar caudal general actualiza ML propio sin cebado de fase") {
  Master m(nullptr, nullptr, nullptr); m.begin(); auto doc = configured(m);
  doc["phase_programs"]["flora"]["zones"][0]["flow_ml_min"] = 0;
  doc["phase_programs"]["flora"]["zones"][0]["prime_s"] = 999;
  CHECK_EQ(post(m, dump(doc)), 200);
  CHECK(m.room().set_phase("flora", cptest::at(12, 0), 1000));
  CHECK_EQ(shot_ms(m.room().effective_programs()[0], 100), 100000U);
  auto update = programs(m); update.remove("programs_by_phase"); update.remove("phase_programs");
  update["zones"][0]["flow_ml_min"] = 120;
  CHECK_EQ(post(m, dump(update)), 200);
  CHECK_EQ(shot_ms(m.room().effective_programs()[0], 100), 50000U);
  CHECK_EQ(m.room().config().irrigation.prime_s[0], 17U);
}

TEST_CASE("programa por fase: room parcial usa caudal existente y recalibra propios atomicamente") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, dump(configured(m))), 200);
  auto doc = programs(m);
  JsonDocument update;
  update["id"] = "cuarto"; update["light_mode"] = "schedule";
  update["on_lux"] = 100; update["off_lux"] = 50;
  update["phase_programs"] = doc["phase_programs"];
  CHECK_EQ(m.api("POST", "/cp/api/room", "", dump(update), cptest::at(12, 0), 2000).status, 200);
  update.clear();
  update["id"] = "cuarto"; update["light_mode"] = "schedule";
  update["on_lux"] = 100; update["off_lux"] = 50;
  update["programs"] = doc["zones"];
  update["programs"][0]["flow_ml_min"] = 120;
  CHECK_EQ(m.api("POST", "/cp/api/room", "", dump(update), cptest::at(12, 0), 3000).status, 200);
  CHECK_EQ(programs(m)["phase_programs"]["flora"]["zones"][0]["flow_ml_min"].as<int>(), 120);
  const std::string before = dump(programs(m));
  update["programs"][0]["flow_ml_min"] = 0;
  CHECK_EQ(m.api("POST", "/cp/api/room", "", dump(update), cptest::at(12, 0), 4000).status, 400);
  CHECK_EQ(dump(programs(m)), before);
}

TEST_CASE("programa por fase: cambio automatico usa propio en el mismo tick") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, dump(configured(m))), 200);
  auto phases = m.room().phases(); phases.set_automatic(true);
  CHECK(phases.schedule("flora", "1970-01-01", "12:00"));
  m.room().set_phases(phases);
  m.tick(cptest::at(11, 59), 1000);
  CHECK_EQ(m.room().phases().active().name, "vege");
  CHECK(!m.room().effective_programs()[0].enabled);
  m.tick(cptest::at(12, 0), 61000);
  CHECK_EQ(m.room().phases().active().name, "flora");
  CHECK(m.room().effective_programs()[0].enabled);
  CHECK_EQ(m.room().program_today().size(), 4U);
}

TEST_CASE("programa por fase: cambio automatico descarta cola programada y conserva activo y manual") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  auto cfg = cptest::irrigation_room();
  ZoneProgram general; general.enabled = true; general.blocks = {{1, 120, 0, 1}};
  cfg.programs = {general, general}; cfg.programs_by_phase = true;
  cfg.phase_programs["flora"] = {ZoneProgram{}, ZoneProgram{}};
  m.room().configure(cfg);
  auto phases = m.room().phases(); phases.set_automatic(true);
  CHECK(phases.schedule("flora", "1970-01-01", "06:01"));
  m.room().set_phases(phases);
  m.tick(cptest::at(6, 0), 1000);
  CHECK_EQ(m.room().irrigation().current_zone(), 1);
  CHECK_EQ(m.room().irrigation().queued(), 1U);
  CHECK(m.room().irrigate_manual(3, 5000));
  m.tick(cptest::at(6, 1), 2000);
  CHECK_EQ(m.room().phases().active().name, "flora");
  CHECK_EQ(m.room().irrigation().current_zone(), 1);
  const auto queue = m.room().irrigation().queue_views();
  CHECK_EQ(queue.size(), 1U);
  if (!queue.empty()) CHECK_EQ(queue[0].zone, 3);
}

TEST_CASE("programa por fase: cancelar cola conserva manual y corrida actual en set_phase set_phases y configure") {
  for (int change = 0; change < 3; ++change) {
    cptest::Sim sim; auto cfg = cptest::irrigation_room();
    ZoneProgram general; general.enabled = true; general.blocks = {{1, 10, 0, 1}};
    cfg.programs = {general, general}; cfg.programs_by_phase = true;
    cfg.phase_programs["flora"] = {ZoneProgram{}, ZoneProgram{}};
    sim.room.configure(cfg); sim.start_at(6 * cptest::H);
    CHECK_EQ(sim.room.irrigation().current_zone(), 1);
    CHECK_EQ(sim.room.irrigation().queued(), 1U);
    CHECK(sim.room.irrigate_manual(3, 5000));
    if (change == 0) CHECK(sim.room.set_phase("flora", sim.wall(), sim.ms()));
    if (change == 1) { auto phases = sim.room.phases(); CHECK(phases.activate("flora")); sim.room.set_phases(phases); }
    if (change == 2) { cfg.phase_programs["vege"] = {ZoneProgram{}, ZoneProgram{}}; sim.room.configure(cfg); }
    CHECK_EQ(sim.room.irrigation().queued(), 1U);
    sim.run_until(6 * cptest::H + 30);
    CHECK_EQ(sim.io.to("riego1/zona1").size(), 2U);
    CHECK(sim.io.to("riego1/zona2").empty());
    CHECK_EQ(sim.io.to("riego1/zona3").size(), 2U);
  }
}

TEST_CASE("programa por fase: reemplaza pendiente del mismo slot con duracion nueva sin repetir activo") {
  cptest::Sim sim; auto cfg = cptest::irrigation_room();
  ZoneProgram general; general.enabled = true; general.blocks = {{1, 10, 0, 1}};
  ZoneProgram own = general; own.blocks[0].amount = 20;
  cfg.programs = {general, general}; cfg.programs_by_phase = true;
  cfg.phase_programs["flora"] = {own, own};
  sim.room.configure(cfg);
  auto phases = sim.room.phases(); auto flora = *phases.find("flora");
  flora.lights_on_minute = phases.active().lights_on_minute;
  flora.light_minutes = phases.active().light_minutes;
  CHECK(phases.upsert(flora)); sim.room.set_phases(phases);
  sim.start_at(6 * cptest::H);
  CHECK_EQ(sim.room.irrigation().current_zone(), 1);
  CHECK_EQ(sim.room.irrigation().queued(), 1U);
  CHECK(sim.room.set_phase("flora", sim.wall(), sim.ms()));
  CHECK_EQ(sim.room.irrigation().queued(), 0U);
  sim.run_until(6 * cptest::H + 45);
  CHECK_EQ(sim.io.to("riego1/zona1").size(), 2U);
  CHECK_EQ(sim.io.to("riego1/zona2").size(), 2U);
  CHECK_EQ(sim.when("riego1/bomba", false, 0) - sim.when("riego1/bomba", true, 0), 10);
  CHECK_EQ(sim.when("riego1/bomba", false, 1) - sim.when("riego1/bomba", true, 1), 20);
}

// El estado dice de qué programa salen los turnos; la web no lo deduce.
TEST_CASE("programa por fase: el estado dice si el programa es el general, el de la fase o el general por falta de uno") {
  PhaseProgramStore store; Master m(&store, nullptr, nullptr); m.begin();
  const auto source = [&]() {
    JsonDocument st;
    CHECK(!deserializeJson(st, m.api("GET", "/cp/api/state", "", "", cptest::at(12, 0), 1000).body));
    return st["irrigation"]["program_source"].as<std::string>();
  };
  CHECK_EQ(source(), std::string("general"));
  CHECK_EQ(post(m, dump(configured(m))), 200);
  CHECK(m.room().set_phase("flora", cptest::at(12, 0), 1000));
  CHECK_EQ(source(), std::string("phase"));
  auto doc = programs(m);
  doc["phase_programs"].remove("flora");
  CHECK_EQ(post(m, dump(doc)), 200);
  CHECK_EQ(source(), std::string("general_fallback"));
}
