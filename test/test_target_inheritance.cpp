#include "controller.h"
#include "harness.h"
using namespace cp;

TEST_CASE("herencia de objetivos: temperatura vacia hereda franja de fase sin perder override propio") {
  PhaseTable phases; const auto &phase = phases.active();
  ControllerConfig c; c.variable = Variable::TEMP; c.targets = {{phase.name, {26.0f, NAN}}};
  Controller ctrl(c); float target = NAN;
  CHECK(ctrl.target_in(phase, true, target)); CHECK_NEAR(target, 26.0f, 1e-6);
  CHECK(ctrl.target_in(phase, false, target)); CHECK_NEAR(target, phase.night.temp_c, 1e-6);
}

TEST_CASE("herencia de objetivos: humedad vacia hereda fase y participa en control con fuente elegida") {
  PhaseTable phases; auto phase = phases.active();
  phase.day.by = HumidityBy::RH; phase.day.rh_pct = 65.0f;
  phase.night.by = HumidityBy::RH; phase.night.rh_pct = 60.0f;
  ControllerConfig c; c.variable = Variable::RH; c.targets = {{phase.name, {NAN, 45.0f}}};
  c.source = {SourceOp::SINGLE, {"fixture"}}; c.band = 5.0f; c.outputs = {{"deshumidificador", Direction::LOWERS}};
  Controller ctrl(c); float target = NAN;
  CHECK(ctrl.target_in(phase, true, target)); CHECK_NEAR(target, phase.day.rh_pct, 1e-6);
  CHECK(ctrl.target_in(phase, false, target)); CHECK_NEAR(target, 45.0f, 1e-6);
  SignalTable signals; signals.set("fixture/rh", phase.day.rh_pct + 10.0f, 1000);
  ControllerContext ctx; ctx.signals = &signals; ctx.phase = &phase; ctx.now_ms = 1000; ctx.light = LightState::ON;
  const auto step = ctrl.step(ctx); CHECK(step.active); CHECK_NEAR(step.target, phase.day.rh_pct, 1e-6);
  bool demand = false; for (const auto &d : step.demands) if (d.role == "deshumidificador") demand = d.on;
  CHECK(demand);
}

TEST_CASE("herencia de objetivos: VPD vacio hereda solo franja que la fase controla por VPD") {
  PhaseTable phases; auto phase = phases.active();
  phase.day.by = HumidityBy::VPD; phase.day.vpd_kpa = 1.3f; phase.night.by = HumidityBy::RH;
  ControllerConfig c; c.variable = Variable::VPD; c.targets = {{phase.name, {NAN, NAN}}};
  Controller ctrl(c); float target = NAN;
  CHECK(ctrl.target_in(phase, true, target)); CHECK_NEAR(target, 1.3f, 1e-6);
  CHECK(!ctrl.target_in(phase, false, target));
  c.targets = {{phase.name, {0.9f, 0.6f}}}; Controller own(c);
  CHECK(own.target_in(phase, false, target)); CHECK_NEAR(target, 0.6f, 1e-6);
}
