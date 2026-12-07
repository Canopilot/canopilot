#include <ArduinoJson.h>
#include "config_json.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "vpd.h"

using namespace cp;
namespace {
WallTime at_day(int day, int hour = 10, int minute = 0) {
  int32_t first = 0; CHECK(parse_phase_date("2026-10-01", first));
  return cptest::at(hour, minute, 0, first + day);
}
JsonDocument get(Master &m, const char *path, const WallTime &wall) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, m.api("GET", std::string("/cp/api/") + path, "", "", wall, 1000).body));
  return doc;
}
int post(Master &m, const char *path, const JsonDocument &doc) {
  std::string body; serializeJson(doc, body);
  return m.api("POST", std::string("/cp/api/") + path, "", body, at_day(0), 100).status;
}
void plan(Master &m, bool current_vpd = false, bool next_vpd = true) {
  auto doc = get(m, "phases", at_day(0));
  doc["automatic"] = true; doc["gradient"] = true;
  auto a = doc["phases"][0], b = doc["phases"][1];
  a["started_on"] = "2026-10-01"; a["duration_days"] = 3; a["next"] = "flora";
  a["light_minutes"] = 1080; a["lights_on"] = "06:00";
  b["light_minutes"] = 720; b["lights_on"] = "08:00";
  for (const char *period : {"day", "night"}) {
    a[period].clear(); a[period]["temp"] = 24; a[period][current_vpd ? "vpd" : "rh"] = current_vpd ? 1.0 : 60.0;
    b[period].clear(); b[period]["temp"] = 24; b[period][next_vpd ? "vpd" : "rh"] = next_vpd ? 1.2 : 40.0;
  }
  CHECK_EQ(post(m, "phases", doc), 200);
}
}

TEST_CASE("gradient edges: conversion HR VPD coincide fisicamente con next y offset de hoja") {
  for (const bool current_vpd : {false, true}) {
    Master m(nullptr, nullptr, nullptr); m.begin(); plan(m, current_vpd, !current_vpd);
    auto room = get(m, "room", at_day(0)); room["leaf_offset"] = -2;
    CHECK_EQ(post(m, "room", room), 200);
    CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.23", "fixture"));
    CHECK(m.registry().confirm("fixture", "fixture", "cuarto", "clima", {
        {"sensor/Temperatura", "fixture/temp", ""}, {"sensor/Humedad", "fixture/rh", ""}}));
    JsonDocument controllers;
    auto controller = controllers["controllers"].to<JsonArray>().add<JsonObject>();
    controller["id"] = "humidity"; controller["variable"] = current_vpd ? "vpd" : "rh";
    controller["band"] = current_vpd ? 0.2 : 5;
    controller["source"]["op"] = "single"; controller["source"]["points"].to<JsonArray>().add("fixture");
    CHECK_EQ(post(m, "controllers", controllers), 200);
    // La API tambien tiene que convertir el dia bien cuando se consulta de noche:
    // usa el offset de sala, no el offset efectivo de ese instante (0 a oscuras).
    m.tick(at_day(2, 2), 1000);
    auto phases = get(m, "phases", at_day(2));
    const auto next = phases["phases"][1];
    const char *field = current_vpd ? "vpd" : "rh";
    const char *derived = current_vpd ? "derived_vpd" : "derived_rh";
    // Dia 2 de N=3 es el extremo: ClimateRamp devuelve el final exacto, sin
    // redondear HR al 1% ni T a 0.5 C. Las T son iguales en ambas fases.
    const float expected = current_vpd ? vpd_leaf_kpa(24, 40, -2) :
        (saturation_vapor_pressure_kpa(22) - 1.2f) / saturation_vapor_pressure_kpa(24) * 100;
    CHECK_NEAR(phases["today"]["day"][field].as<float>(), expected, 0.0001);
    // Solo los campos derivados del JSON redondean: 0.1% HR o 0.01 kPa.
    const float display_tolerance = current_vpd ? 0.0051f : 0.051f;
    CHECK_NEAR(phases["today"]["day"][field].as<float>(), next["day"][derived].as<float>(), display_tolerance);
    CHECK_NEAR(phases["today"]["night"][field].as<float>(), next["night"][derived].as<float>(), display_tolerance);
    m.tick(at_day(2), 2000);
    auto state = get(m, "state", at_day(2));
    CHECK_NEAR(state["controllers"][0]["target"].as<float>(), expected, 0.0001);
  }
}

TEST_CASE("gradient edges: conversion de HR saturada produce VPD efectivo cero valido") {
  PhaseTable table; table.set_automatic(true); table.set_gradient(true);
  Phase a = table.active(), b = *table.find("flora");
  a.started_on = "2026-10-01"; a.duration_days = 3; a.next = b.name;
  a.day = setpoint_by_vpd(24, 1); a.night = setpoint_by_vpd(24, 1);
  b.day = setpoint_by_rh(24, 100); b.night = setpoint_by_rh(24, 100);
  CHECK(table.upsert(a)); CHECK(table.upsert(b));
  const auto phase = table.climate_phase(a, -2);
  const auto day = phase_setpoint(phase, true, 2), night = phase_setpoint(phase, false, 2);
  CHECK_NEAR(day.vpd_kpa, 0, 0.0001); CHECK_NEAR(night.vpd_kpa, 0, 0.0001);
  JsonDocument doc; write_phase(doc.to<JsonObject>(), phase, -2, 2);
  Phase restored; std::string error;
  CHECK(read_phase(doc.as<JsonObjectConst>(), restored, error, true));
  CHECK_NEAR(restored.day.vpd_kpa, 0, 0.0001);
}

TEST_CASE("gradient edges: VPD imposible no genera objetivo HR negativo") {
  PhaseTable table; table.set_automatic(true); table.set_gradient(true);
  Phase a = table.active(), b = *table.find("flora");
  a.started_on = "2026-10-01"; a.duration_days = 3; a.next = b.name;
  a.day = setpoint_by_rh(24, 60); b.day = setpoint_by_vpd(24, 2.8f);
  CHECK(table.upsert(a)); CHECK(table.upsert(b));
  const auto effective = table.climate_phase(a, -5);
  CHECK(!effective.day_ramp.humidity.final);
  CHECK_NEAR(phase_setpoint(effective, true, 2).rh_pct, 60, 0.0001);
}

TEST_CASE("gradient edges: salto cambia CO2 y fotoperiodo discretos con clima y nivel ya en destino") {
  Master m(nullptr, nullptr, nullptr); m.begin(); plan(m);
  // Nivel guardado directo: la prueba del plan no requiere equipo fisico ni habilitar un dimmer.
  auto phases = m.room().phases();
  Phase a = phases.active(), b = *phases.find("flora");
  a.light_pct = 35; b.light_pct = 80;
  CHECK(phases.upsert(a)); CHECK(phases.upsert(b)); m.room().set_phases(phases);
  auto config = m.room().config();
  config.roles["luz"] = {"fixture/lamp"};
  config.output_sources["fixture/lamp"] = {"fixture", "switch/Luz"};
  ControllerConfig co2; co2.id = "gas"; co2.variable = Variable::CO2;
  co2.band = 100; co2.co2_night = true;
  co2.targets = {{"vege", {900, 600}}, {"flora", {700, 400}}};
  co2.source = {SourceOp::SINGLE, {"fixture"}}; config.controllers = {co2};
  m.room().configure(config);
  for (const auto &wall : {at_day(2), at_day(3, 7, 59)}) {
    const uint32_t ms = wall.day == at_day(2).day ? 1000 : 2000;
    // CO2 mira la luz efectiva: horario resuelto y observacion fresca ON.
    m.room().on_device_state("fixture/lamp", true, wall, ms);
    m.tick(wall, ms);
    CHECK_EQ(m.room().phases().active().name, "vege");
    CHECK_EQ(m.room().phases().active().light_pct, 35);
    CHECK_EQ(m.room().phases().light_pct(m.room().phases().active(), m.room().ramp_day(m.room().phases().active(), wall)), 80);
    CHECK_EQ(m.room().light().schedule().minutes_on, 1080);
    CHECK(m.room().light().state() == LightState::ON);
    CHECK_NEAR(m.room().controller_steps()[0].target, 900, 0.0001);
  }
  m.room().on_device_state("fixture/lamp", true, at_day(3, 8), 3000);
  m.tick(at_day(3, 8), 3000);
  CHECK_EQ(m.room().phases().active().name, "flora");
  CHECK_EQ(m.room().phases().active().light_pct, 80);
  CHECK_EQ(m.room().light().schedule().on_minute, 8 * 60);
  CHECK_EQ(m.room().light().schedule().minutes_on, 720);
  CHECK_NEAR(m.room().controller_steps()[0].target, 700, 0.0001);
  m.room().on_device_state("fixture/lamp", false, at_day(3, 20), 4000);
  m.tick(at_day(3, 20), 4000);
  CHECK(m.room().light().state() == LightState::OFF);
  CHECK_NEAR(m.room().controller_steps()[0].target, 400, 0.0001);
}
