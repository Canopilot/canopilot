#include <ArduinoJson.h>
#include <algorithm>
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
namespace {
WallTime light_day(int day, int hour = 10) {
  int32_t first = 0; CHECK(parse_phase_date("2026-10-01", first));
  return cptest::at(hour, 0, 0, first + day);
}
PhaseTable light_plan(int from = 30, int to = 90) {
  PhaseTable table; table.set_automatic(true); table.set_gradient(true);
  Phase a = table.active(), b = *table.find("flora");
  a.started_on = "2026-10-01"; a.duration_days = 5; a.next = b.name; a.light_pct = from;
  b.light_pct = to; b.lights_on_minute = 8 * 60;
  CHECK(table.upsert(a)); CHECK(table.upsert(b));
  return table;
}
JsonDocument phases_at(Master &m, int day) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/phases", "", "", light_day(day), 1000).body));
  return doc;
}
struct DimRoom {
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};
  const std::string dim = "fixture/dim";
  DimRoom() {
    RoomConfig config;
    config.output_sources[dim] = {"fixture", "light/Luz"};
    config.roles["luz"] = {dim}; config.dimmable_outputs.insert(dim);
    room.configure(config); room.set_phases(light_plan());
  }
  void tick(int day, uint32_t ms) {
    room.on_device_state(dim, true, light_day(day), ms);
    room.tick(light_day(day), ms);
  }
  void expect_dim(int pct, const std::string &cause = "fase") {
    bool found = false;
    for (const auto &c : io.to(dim)) if (c.kind == CommandKind::DIM) {
      found = true; CHECK_NEAR(c.level_pct, pct, 0.0001); CHECK_EQ(c.cause, cause);
    }
    CHECK(found); CHECK_EQ(room.light_level_pct(), pct);
  }
};
}

TEST_CASE("gradient dimmer: ascenso descenso y extremos enteros sin mutar fase ni horas") {
  for (const bool ascending : {false, true}) {
    auto table = light_plan(ascending ? 30 : 90, ascending ? 90 : 30);
    const auto &a = table.active();
    for (int day = 0; day <= 6; ++day) {
      const int step = std::min(day, 4) * 15;
      CHECK_EQ(table.light_pct(a, day), ascending ? 30 + step : 90 - step);
    }
    CHECK_EQ(table.light_pct(a, -1), a.light_pct);
    CHECK_EQ(a.light_pct, ascending ? 30 : 90);
    CHECK_EQ(a.light_minutes, 1080); CHECK_EQ(a.lights_on_minute, 360);
    Phase one = a; one.duration_days = 1;
    CHECK_EQ(table.light_pct(one, 0), ascending ? 90 : 30);
    Phase rounding = a; rounding.light_pct = 31;
    CHECK_EQ(table.light_pct(rounding, 2), ascending ? 61 : 31);
  }
}

TEST_CASE("gradient dimmer: ambos flags y destino fecha duracion son necesarios") {
  for (bool automatic : {false, true}) for (bool gradient : {false, true}) {
    auto table = light_plan(); table.set_automatic(automatic); table.set_gradient(gradient);
    CHECK_EQ(table.light_pct(table.active(), 2), automatic && gradient ? 60 : 30);
  }
  for (int missing = 0; missing < 5; ++missing) {
    auto table = light_plan(); Phase a = table.active();
    if (missing == 0) a.next.clear();
    if (missing == 1) a.next = "inexistente";
    if (missing == 2) a.next = a.name;
    if (missing == 3) a.started_on.clear();
    if (missing == 4) a.duration_days = 0;
    CHECK_EQ(table.light_pct(a, 2), 30);
  }
}

TEST_CASE("gradient dimmer: nivel ausente en cualquiera de los extremos nunca interpola") {
  for (const auto &pair : {std::pair<int, int>{-1, 90}, {30, -1}, {-1, -1}}) {
    auto table = light_plan(pair.first, pair.second);
    for (const int day : {0, 2, 4, 10}) CHECK_EQ(table.light_pct(table.active(), day), pair.first);
  }
}

TEST_CASE("gradient dimmer: rampa manual climatica es independiente y API muestra efectivo sin persistirlo") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  auto table = light_plan(); Phase a = table.active();
  a.day_ramp.temp.final = 19; CHECK(table.upsert(a)); m.room().set_phases(table);
  const auto doc = phases_at(m, 2);
  CHECK_EQ(doc["today"]["light_pct"].as<int>(), 60);
  CHECK_EQ(doc["phases"][0]["light_pct"].as<int>(), 30);
  CHECK_EQ(table.light_pct(a, 2), 60);
  CHECK_NEAR(phase_setpoint(table.climate_phase(a), true, 4).temp_c, 19, 0.0001);
  a.light_pct = -1; CHECK(table.upsert(a)); m.room().set_phases(table);
  CHECK(phases_at(m, 2)["today"]["light_pct"].isNull());
}

TEST_CASE("gradient dimmer: Room envia DIM diario una vez y conserva el horario hasta el salto") {
  DimRoom s;
  for (int day = 0; day < 5; ++day) {
    s.io.sent.clear(); s.tick(day, 1000 + day * 1000); s.expect_dim(30 + day * 15);
    CHECK_EQ(s.room.phases().active().light_pct, 30);
    CHECK_EQ(s.room.light().schedule().on_minute, 360);
    CHECK_EQ(s.room.light().schedule().minutes_on, 1080);
    s.io.sent.clear(); s.tick(day, 1500 + day * 1000);
    for (const auto &c : s.io.sent) CHECK(c.kind != CommandKind::DIM);
  }
}

TEST_CASE("gradient dimmer: nivel manual gana durante el plan y al soltar vuelve al efectivo actual") {
  DimRoom s; s.tick(0, 1000);
  CHECK(s.room.manual(s.dim, true, 2000, 0, "", NAN, 42) == nullptr);
  s.io.sent.clear(); s.tick(1, 2000); s.expect_dim(42, "manual");
  s.io.sent.clear(); s.tick(2, 3000);
  CHECK_EQ(s.room.light_level_pct(), 42);
  for (const auto &c : s.io.sent) CHECK(c.kind != CommandKind::DIM);
  s.room.manual_release(s.dim);
  s.io.sent.clear(); s.tick(3, 4000); s.expect_dim(75);
}

TEST_CASE("nivel de luz: soltar el manual de una salida que no es de luz no reordena el nivel") {
  DimRoom s; s.tick(0, 1000); s.tick(0, 2000);
  CHECK(s.room.manual("fixture/fan", false, 3000, 0) == nullptr);
  s.tick(0, 3000);
  s.io.sent.clear();
  s.room.manual_release("fixture/fan");
  s.tick(0, 4000); s.tick(0, 5000);
  for (const auto &c : s.io.sent) CHECK(c.kind != CommandKind::DIM);
}

TEST_CASE("gradient dimmer: regla retenida cruza el punto medio y manual restaura regla hasta liberarla") {
  DimRoom s;
  Rule rule; rule.id = "limite"; rule.trigger.kind = TriggerKind::SENSOR;
  rule.trigger.key = "fixture/temp"; rule.trigger.value = 50;
  Action dim; dim.kind = ActionKind::DIM; dim.output = s.dim; dim.level_pct = 20;
  rule.actions = {dim}; s.room.rules().set_rules({rule});
  s.room.on_sensor("fixture/temp", 10, 1000); s.tick(0, 1000);
  s.room.on_sensor("fixture/temp", 80, 1500);
  s.io.sent.clear(); s.tick(0, 1500); s.expect_dim(20, "regla:limite");
  s.io.sent.clear(); s.tick(1, 2000); s.expect_dim(20, "regla");
  s.io.sent.clear(); s.tick(2, 3000); s.expect_dim(20, "regla");
  CHECK_EQ(std::string(s.room.light_level_source()), "regla");
  CHECK(s.room.manual(s.dim, true, 4000, 0, "", NAN, 42) == nullptr);
  s.io.sent.clear(); s.tick(2, 4000); s.expect_dim(42, "manual");
  s.room.manual_release(s.dim);
  s.io.sent.clear(); s.tick(3, 5000); s.expect_dim(20, "regla");
  s.room.release_reassigned_outputs({}, {}, {"regla:limite"}, 6000);
  s.io.sent.clear(); s.tick(3, 6000); s.expect_dim(75);
}
