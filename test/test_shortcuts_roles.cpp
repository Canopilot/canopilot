#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;

namespace {
int switches(const cptest::FakeIo &io, const std::string &output, bool on) {
  int count = 0;
  for (const auto &command : io.sent)
    if (command.output == output && command.kind == CommandKind::SWITCH && command.on == on) ++count;
  return count;
}
std::vector<float> dims(const cptest::FakeIo &io, const std::string &output) {
  std::vector<float> result;
  for (const auto &command : io.sent)
    if (command.output == output && command.kind == CommandKind::DIM) result.push_back(command.level_pct);
  return result;
}
ControllerConfig gas_controller(const std::string &role) {
  ControllerConfig controller;
  controller.id = "gas"; controller.variable = Variable::CO2;
  controller.source = {SourceOp::SINGLE, {"sensor"}};
  controller.targets = {{"vege", {800, 800}}}; controller.band = 100;
  controller.outputs = {{role, Direction::RAISES}};
  return controller;
}
struct AuditLight {
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};
  AuditLight() {
    RoomConfig cfg;
    cfg.roles["luz"] = {"p/light"}; cfg.output_sources["p/light"] = {"p", "light/Light"};
    cfg.dimmable_outputs.insert("p/light"); room.configure(cfg);
  }
  void report(float level, uint32_t ms) {
    OutputReport report;
    report.has_on = true; report.on = true; report.has_level = true; report.level = level;
    room.on_device_report("p/light", report, cptest::at(10, 0), ms);
  }
};
}

TEST_CASE("atajos: calefactor ON no abre una salida que sube CO2") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles["calefactor"] = {"p/burner"}; cfg.roles["luz"] = {"p/light"};
  cfg.output_sources["p/burner"] = {"p", "switch/Burner"};
  cfg.output_sources["p/light"] = {"p", "switch/Light"};
  cfg.controllers = {gas_controller("calefactor")}; room.configure(cfg);
  room.tick(cptest::at(10, 0), 0);
  room.on_device_state("p/light", true, cptest::at(10, 0), 100);
  room.on_device_state("p/burner", false, cptest::at(10, 0), 100);
  room.on_sensor("sensor/co2", 3000, 100);
  room.tick(cptest::at(10, 0), 1000);
  room.set_shortcut("calor", "Calor", {{"calefactor", "on"}}, 2000);
  room.tick(cptest::at(10, 0, 2), 2000);
  CHECK(!room.output_forced_on("p/burner"));
  CHECK_EQ(switches(io, "p/burner", true), 0);
}

TEST_CASE("atajos: alias de CO2 y riego no reciben ON de atajo ni base ventilador") {
  for (int kind = 0; kind < 7; ++kind) {
    cptest::FakeIo io; Room room(&io, nullptr, nullptr);
    RoomConfig cfg;
    const std::string output = kind == 2 ? "p/co2" : "p/shared";
    cfg.roles["ventilador"] = {output}; cfg.roles["calefactor"] = {output};
    cfg.roles["luz"] = {"p/light"};
    cfg.output_sources[output] = {"p", "switch/Shared"};
    cfg.output_sources["p/light"] = {"p", "switch/Light"};
    if (kind == 0) cfg.roles["co2_valvula"] = {output};
    if (kind == 1) cfg.roles["co2"] = {output};
    if (kind == 3) {
      auto controller = gas_controller("ventilador"); controller.enabled = false;
      cfg.controllers = {controller};
    }
    if (kind == 4) cfg.irrigation.pump = output;
    if (kind == 5) cfg.roles["zona3"] = {output};
    if (kind == 6) cfg.irrigation.zone_valves = {output};
    room.configure(cfg); room.tick(cptest::at(10, 0), 0);
    room.on_device_state("p/light", true, cptest::at(10, 0), 100);
    room.on_device_state(output, false, cptest::at(10, 0), 100);
    room.tick(cptest::at(10, 0, 1), 1000);
    room.set_shortcut("calor", "Calor", {{"calefactor", "on"}, {"ventilador", "on"}}, 2000);
    room.tick(cptest::at(10, 0, 2), 2000);
    CHECK(!room.output_forced_on(output));
    CHECK_EQ(switches(io, output, true), 0);
    Command pending; pending.output = output; pending.on = true;
    for (const auto &cause : {"ventilación", "reafirma ventilación"}) {
      pending.cause = cause; CHECK(!room.command_allowed(pending));
    }
    pending.cause = "causa editada"; pending.shortcut = std::make_shared<ShortcutRun>("calor");
    CHECK(!room.command_allowed(pending));
  }
}

TEST_CASE("atajos: cambiar un ventilador a inyector retira su base ON anterior") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr);
  RoomConfig cfg; cfg.roles["ventilador"] = {"p/shared"};
  room.configure(cfg); room.tick(cptest::at(10, 0), 0);
  CHECK_EQ(switches(io, "p/shared", true), 1);
  room.on_device_state("p/shared", true, cptest::at(10, 0), 100);
  auto controller = gas_controller("ventilador"); controller.enabled = false;
  cfg.controllers = {controller}; room.configure(cfg); io.sent.clear();
  room.tick(cptest::at(10, 0, 1), 1000);
  CHECK_EQ(switches(io, "p/shared", true), 0);
  CHECK_EQ(switches(io, "p/shared", false), 1);
}

TEST_CASE("atajos: quitar rol ventilador al pasar a CO2 o riego corta la base vieja") {
  for (const auto &role : {"co2_valvula", "bomba"}) {
    cptest::FakeIo io; Room room(&io, nullptr, nullptr);
    RoomConfig cfg; cfg.roles["ventilador"] = {"p/shared"};
    room.configure(cfg); room.tick(cptest::at(10, 0), 0);
    CHECK_EQ(switches(io, "p/shared", true), 1);
    room.on_device_state("p/shared", true, cptest::at(10, 0), 100);
    cfg.roles.erase("ventilador"); cfg.roles[role] = {"p/shared"};
    room.configure(cfg); io.sent.clear(); room.tick(cptest::at(10, 0, 1), 1000);
    CHECK_EQ(switches(io, "p/shared", true), 0);
    CHECK_EQ(switches(io, "p/shared", false), 1);
  }
}

TEST_CASE("atajos: bomba fijada en corrida sigue protegida al cambiar la configuracion") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr);
  RoomConfig cfg; cfg.irrigation.pump = "p/old";
  cfg.output_sources["p/old"] = {"p", "switch/Old"};
  room.configure(cfg); CHECK(room.irrigate_manual(1, 60000));
  room.tick(cptest::at(10, 0), 0); CHECK(room.irrigation().running());
  cfg.irrigation.pump = "p/new"; cfg.roles["ventilador"] = {"p/old"};
  cfg.roles["calefactor"] = {"p/old"}; room.configure(cfg);
  CHECK(room.irrigation_controls_output("p/old"));
  room.set_shortcut("calor", "Calor", {{"calefactor", "on"}}, 1000);
  CHECK(!room.output_forced_on("p/old"));
  Command command; command.output = "p/old"; command.on = true; command.cause = "ventilación";
  CHECK(!room.command_allowed(command));
  room.tick(cptest::at(10, 0, 1), 1000);
  CHECK(room.arbiter().resolve("p/old").cause != "ventilación");
}

TEST_CASE("atajos: DIM de un atajo tampoco actua sobre una luz del grupo CO2") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr);
  RoomConfig cfg; cfg.roles["luz"] = {"p/co2"}; cfg.dimmable_outputs = {"p/co2"};
  room.configure(cfg); room.tick(cptest::at(10, 0), 0);
  room.on_device_state("p/co2", true, cptest::at(10, 0), 100);
  room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  room.tick(cptest::at(10, 0, 1), 1000);
  CHECK(dims(io, "p/co2").empty());
  Command command; command.output = "p/co2"; command.kind = CommandKind::DIM; command.level_pct = 60;
  command.cause = "fin de atajo"; CHECK(!room.command_allowed(command));
}

TEST_CASE("atajos: Stop de noche conserva restauracion hasta el siguiente encendido") {
  AuditLight b;
  b.room.tick(cptest::at(23, 59), 0); b.report(60, 100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.room.tick(cptest::at(23, 59, 1), 1000);
  b.room.tick(cptest::at(0, 0, 0, 1), 60000);
  b.room.on_device_state("p/light", false, cptest::at(0, 0, 0, 1), 60100);
  b.room.set_shortcut("", "", {}, 61000); b.io.sent.clear();
  b.room.tick(cptest::at(0, 0, 1, 1), 61000); CHECK(dims(b.io, "p/light").empty());
  b.room.tick(cptest::at(23, 59, 0, 1), 90000);
  b.room.on_device_state("p/light", true, cptest::at(23, 59, 0, 1), 90100);
  b.room.tick(cptest::at(23, 59, 1, 1), 91000);
  const auto restored = dims(b.io, "p/light");
  CHECK_EQ(restored.size(), 1U);
  if (!restored.empty()) CHECK_NEAR(restored.back(), 60, .001f);
}

TEST_CASE("atajos: OFF de ventilador sin duracion se ignora sin pulso y explica el motivo") {
  cptest::FakeIo io; cptest::FakeLog log; Room room(&io, nullptr, &log);
  RoomConfig cfg; cfg.roles["ventilador"] = {"p/fan"}; cfg.output_sources["p/fan"] = {"p", "switch/Fan"};
  Rule rule; rule.id = "noche"; rule.trigger.kind = TriggerKind::TIME_OF_DAY; rule.trigger.minute_of_day = 10 * 60 + 1;
  Action off; off.output = "p/fan"; off.on = false; rule.actions = {off}; cfg.rules = {rule};
  room.configure(cfg); room.tick(cptest::at(10, 0), 0);
  room.on_device_state("p/fan", true, cptest::at(10, 0), 100);
  room.tick(cptest::at(10, 1), 60000); room.tick(cptest::at(10, 1, 1), 61000);
  room.tick(cptest::at(10, 2), 120000);
  CHECK_EQ(switches(io, "p/fan", false), 0); CHECK_EQ(switches(io, "p/fan", true), 1);
  bool explained = false;
  for (const auto &record : log.records)
    if (record.kind == LogKind::EVENT && record.id == "p/fan" && record.cause == "regla:noche" &&
        record.value.find("requiere duración") != std::string::npos) explained = true;
  CHECK(explained);
}

TEST_CASE("atajos: reporte viejo tras Stop no cambia normal ni rearma DIM manual") {
  AuditLight b;
  b.room.tick(cptest::at(10, 0), 0);
  b.room.manual("p/light", true, 100, 0, "", NAN, 60);
  b.room.tick(cptest::at(10, 0, 1), 1000); b.report(60, 1100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 2000);
  b.room.tick(cptest::at(10, 0, 2), 2000); b.report(10, 2500);
  b.room.set_shortcut("", "", {}, 3000);
  b.room.tick(cptest::at(10, 0, 3), 3000);
  auto sent = dims(b.io, "p/light"); CHECK(!sent.empty());
  if (!sent.empty()) CHECK_NEAR(sent.back(), 60, .001f);
  b.io.sent.clear(); b.report(10, 3200);
  b.room.tick(cptest::at(10, 0, 4), 4000);
  CHECK(dims(b.io, "p/light").empty()); CHECK_NEAR(b.room.normal_levels().at("p/light"), 60, .001f);
  b.report(60, 4200); b.io.sent.clear(); b.report(10, 4300);
  b.room.tick(cptest::at(10, 0, 5), 5000); CHECK(dims(b.io, "p/light").empty());
  CHECK_NEAR(b.room.normal_levels().at("p/light"), 60, .001f);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 5000);
  b.room.tick(cptest::at(10, 0, 5), 5000); b.room.set_shortcut("", "", {}, 5001);
  b.room.tick(cptest::at(10, 0, 5), 5001);
  sent = dims(b.io, "p/light"); CHECK(!sent.empty());
  if (!sent.empty()) CHECK_NEAR(sent.back(), 60, .001f);
  b.io.sent.clear();
  b.room.manual("p/light", true, 5100, 0, "", NAN, 35);
  b.room.tick(cptest::at(10, 0, 6), 6000);
  sent = dims(b.io, "p/light"); CHECK_EQ(sent.size(), 1U);
  if (!sent.empty()) CHECK_NEAR(sent.back(), 35, .001f);
}

TEST_CASE("atajos: el extractor es el rol fijo: su salida prendida frena CO2; otro nombre de rol no cuenta") {
  cptest::FakeIo io; Room room(&io, nullptr, nullptr);
  RoomConfig cfg; cfg.roles["co2_valvula"] = {"p/gas"}; cfg.roles["luz"] = {"p/light"};
  cfg.roles["extrator"] = {"p/exhaust"};
  cfg.controllers = {gas_controller("co2_valvula")}; room.configure(cfg);
  room.tick(cptest::at(10, 0), 0);
  room.on_device_state("p/light", true, cptest::at(10, 0), 100);
  room.on_device_state("p/gas", false, cptest::at(10, 0), 100);
  room.on_device_state("p/exhaust", true, cptest::at(10, 0), 100);
  room.on_sensor("sensor/co2", 400, 100); room.tick(cptest::at(10, 0, 1), 1000);
  CHECK(room.controller_steps()[0].why != ControllerWhy::CO2_EXHAUST);  // "extrator" no es el extractor
  cfg.roles["extractor"] = {"p/fan"}; room.configure(cfg);
  room.on_device_state("p/fan", true, cptest::at(10, 0), 1500);
  io.sent.clear();
  room.tick(cptest::at(10, 0, 2), 2000);
  CHECK(room.controller_steps()[0].why == ControllerWhy::CO2_EXHAUST);
  CHECK_EQ(switches(io, "p/gas", true), 0);
  room.on_device_state("p/fan", false, cptest::at(10, 0), 2500);
  room.tick(cptest::at(10, 0, 3), 3000);
  CHECK(room.controller_steps()[0].why != ControllerWhy::CO2_EXHAUST);
}
