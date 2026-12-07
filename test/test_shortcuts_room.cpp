#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;

namespace {
struct ShortcutRoom {
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};
  RoomConfig cfg;
  ShortcutRoom() {
    cfg.roles["ventilador"] = {"p/fan"};
    cfg.roles["luz"] = {"p/light"};
    cfg.output_sources["p/fan"] = {"p", "switch/Fan"};
    cfg.output_sources["p/light"] = {"p", "light/Light"};
    cfg.dimmable_outputs.insert("p/light");
    room.configure(cfg);
  }
  void tick(uint32_t ms, int hour = 10, int minute = 0, int second = 0) {
    room.tick(cptest::at(hour, minute, second), ms);
  }
  void state(const std::string &output, bool on, uint32_t ms) {
    room.on_device_state(output, on, cptest::at(10, 0), ms);
  }
  void level(float percent, uint32_t ms) {
    OutputReport report;
    report.has_on = true; report.on = true; report.has_level = true; report.level = percent;
    room.on_device_report("p/light", report, cptest::at(10, 0), ms);
  }
  void stop(uint32_t ms) { room.set_shortcut("", "", {}, ms); }
};

void switch_is(const cptest::FakeIo &io, const std::string &output, bool on) {
  const Command *last = nullptr;
  for (const auto &command : io.sent)
    if (command.output == output && command.kind == CommandKind::SWITCH) last = &command;
  CHECK(last != nullptr);
  if (last != nullptr) CHECK_EQ(last->on, on);
}

void dim_is(const cptest::FakeIo &io, float percent) {
  const Command *last = nullptr;
  for (const auto &command : io.sent)
    if (command.output == "p/light" && command.kind == CommandKind::DIM) last = &command;
  CHECK(last != nullptr);
  if (last != nullptr) CHECK_NEAR(last->level_pct, percent, 0.001f);
}

bool has_dim(const cptest::FakeIo &io) {
  for (const auto &command : io.sent) if (command.kind == CommandKind::DIM) return true;
  return false;
}

Rule timed_action(const Action &action) {
  Rule rule;
  rule.id = "durante"; rule.trigger.kind = TriggerKind::TIME_OF_DAY;
  rule.trigger.minute_of_day = 10 * 60 + 1;
  rule.actions = {action};
  return rule;
}
}  // namespace

TEST_CASE("atajos Room: fumigar apaga ventilador y luz; Stop devuelve sus automatizaciones") {
  ShortcutRoom b;
  b.tick(0); b.state("p/fan", true, 0); b.state("p/light", true, 0);
  switch_is(b.io, "p/fan", true); switch_is(b.io, "p/light", true);
  b.room.set_shortcut("fumigar", "Fumigar", {{"co2", "off"}, {"extractor", "off"},
                          {"ventilador", "off"}, {"luz", "off"}}, 1000);
  b.tick(1000);
  switch_is(b.io, "p/fan", false); switch_is(b.io, "p/light", false);
  b.room.manual("p/fan", true, 1100);
  CHECK(!b.room.arbiter().has_claim("p/fan", Owner::MANUAL));
  b.state("p/fan", false, 1500); b.state("p/light", false, 1500);
  b.stop(2000); b.tick(2000);
  switch_is(b.io, "p/fan", true); switch_is(b.io, "p/light", true);
}

TEST_CASE("atajos Room: reemplazo inmediato y acciones activas copiadas") {
  ShortcutRoom b;
  std::vector<ShortcutAction> actions{{"ventilador", "off"}, {"luz", "off"}};
  b.room.set_shortcut("primero", "Primero", actions, 0);
  actions[0].action = "on";
  CHECK(b.room.output_paused("p/fan"));
  b.tick(0); b.state("p/fan", false, 500); b.state("p/light", false, 500);
  b.room.set_shortcut("segundo", "Segundo", {{"ventilador", "on"}}, 1000);
  CHECK(!b.room.output_paused("p/light")); CHECK(b.room.output_forced_on("p/fan"));
  b.tick(1000);
  switch_is(b.io, "p/fan", true); switch_is(b.io, "p/light", true);
  b.io.sent.clear();
  b.stop(1500);
  b.room.set_shortcut("segundo", "Segundo", {{"ventilador", "on"}}, 2000);
  b.tick(2000);  // parar y arrancar el mismo id vuelve a reafirmar la orden
  switch_is(b.io, "p/fan", true);
}

TEST_CASE("atajos Room: reafirmar registro activo conserva manual OFF aceptado y su plazo") {
  ShortcutRoom b;
  const std::vector<ShortcutAction> actions{{"ventilador", "off"}};
  b.room.set_shortcut("fumigar", "Fumigar", actions, 1000);
  b.room.manual("p/fan", false, 2000, 60000);
  b.room.set_shortcut("fumigar", "Fumigar", actions, 3000);
  CHECK(b.room.arbiter().has_claim("p/fan", Owner::MANUAL));
  CHECK_EQ(b.room.arbiter().resolve("p/fan").since_ms, 2000U);
  CHECK_EQ(b.room.arbiter().resolve("p/fan").duration_ms, 60000U);
}

TEST_CASE("atajos Room: prender gana a manual y reglas; Stop no reproduce el on forzado") {
  ShortcutRoom b;
  b.cfg.roles["extractor"] = {"p/exhaust"};
  Action off; off.output = "p/exhaust"; off.on = false; off.duration_ms = 60000;
  b.cfg.rules = {timed_action(off)}; b.room.configure(b.cfg);
  b.room.manual("p/exhaust", false, 0); b.tick(0); b.state("p/exhaust", false, 500);
  b.room.set_shortcut("aire", "Aire", {{"extractor", "on"}}, 1000);
  b.tick(1000); switch_is(b.io, "p/exhaust", true);
  b.room.manual("p/exhaust", false, 2000);
  CHECK(!b.room.arbiter().has_claim("p/exhaust", Owner::MANUAL));
  b.tick(60000, 10, 1); switch_is(b.io, "p/exhaust", true);
  CHECK(!b.room.arbiter().has_claim("p/exhaust", Owner::RULE));
  Command contrary; contrary.output = "p/exhaust";
  CHECK(!b.room.command_allowed(contrary));
  contrary.kind = CommandKind::DIM; contrary.level_pct = 0;
  CHECK(!b.room.command_allowed(contrary));
  b.state("p/exhaust", true, 60000); b.stop(61000); b.tick(61000, 10, 1, 1);
  switch_is(b.io, "p/exhaust", false);
}

TEST_CASE("atajos Room: luz al X bloquea todos los otros DIM y restaura ultimo DIM de regla") {
  ShortcutRoom b;
  Action dim; dim.kind = ActionKind::DIM; dim.output = "p/light"; dim.level_pct = 35;
  b.cfg.rules = {timed_action(dim)}; b.room.configure(b.cfg);
  b.tick(0); b.level(70, 100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000); dim_is(b.io, 10);
  b.level(10, 2000);  // eco del atajo: no debe perder el normal de 70
  Command command; command.output = "p/light"; command.kind = CommandKind::DIM;
  command.level_pct = 10; command.cause = "regla:igual";
  CHECK(!b.room.command_allowed(command));
  command.cause = "atajo:tenue"; CHECK(!b.room.command_allowed(command));  // el texto solo no es atajo
  CHECK(b.room.sent_command("p/light", command));  // la orden sellada del atajo, sí
  CHECK(b.room.command_allowed(command));
  b.io.sent.clear(); b.tick(60000, 10, 1);
  CHECK(!has_dim(b.io));  // el 35 se guarda, sin llegar a la salida
  b.stop(61000); b.tick(61000, 10, 1, 1);
  dim_is(b.io, 35);
}

TEST_CASE("atajos Room: eco no pisa normal; reporte externo se guarda y reafirma el porcentaje") {
  ShortcutRoom b;
  b.tick(0); b.level(70, 100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000); b.level(10, 2000); b.stop(3000); b.tick(3000);
  dim_is(b.io, 70);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 4000);
  b.tick(4000); b.level(45, 5000); b.io.sent.clear(); b.tick(5000);
  dim_is(b.io, 10);
  b.stop(6000); b.tick(6000); dim_is(b.io, 45);
}

TEST_CASE("atajos Room: nivel manual pedido durante atajo se restaura al terminar") {
  ShortcutRoom b;
  b.tick(0); b.level(70, 100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000); b.io.sent.clear();
  b.room.manual("p/light", true, 2000, 0, "", NAN, 65);
  b.tick(2000); CHECK(!has_dim(b.io));
  b.stop(3000); b.tick(3000); dim_is(b.io, 65);
}

TEST_CASE("atajos Room: ultimo nivel reportado durante el atajo prevalece sobre DIM manual anterior") {
  ShortcutRoom b;
  b.tick(0); b.state("p/light", true, 100);
  b.room.manual("p/light", true, 200, 0, "", NAN, 70);
  b.tick(200); dim_is(b.io, 70);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000); b.level(45, 2000);
  b.tick(2000); dim_is(b.io, 10);
  b.stop(3000); b.tick(3000); dim_is(b.io, 45);
  b.tick(4000); dim_is(b.io, 45);
}

TEST_CASE("atajos Room: reporte del porcentaje impuesto tras reboot no pisa normal persistido") {
  ShortcutRoom b;
  b.room.restore_normal_levels({{"p/light", 70}});
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 0);
  b.level(10, 100);  // llega del nodo antes del primer tick y del primer DIM de este arranque
  CHECK_NEAR(b.room.normal_levels().at("p/light"), 70, 0.001f);
  b.tick(1000); dim_is(b.io, 10);
  b.stop(2000); b.tick(2000); dim_is(b.io, 70);
}

TEST_CASE("atajos Room: luz al X sin nivel normal restaura 100 por ciento") {
  ShortcutRoom b;
  b.tick(0); b.state("p/light", true, 100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000); dim_is(b.io, 10);
  b.stop(2000); b.tick(2000); dim_is(b.io, 100);
}

TEST_CASE("atajos Room: reintenta DIM fallido y restauracion; eco cuantizado conserva nivel normal") {
  struct DimIo : cptest::FakeIo {
    bool fail_dim{false};
    bool send(const Command &command, std::string &reason) override {
      if (fail_dim && command.kind == CommandKind::DIM) { reason = "fallo de prueba"; return false; }
      return FakeIo::send(command, reason);
    }
    OutputReport expected_report(const Command &command) const override {
      auto report = FakeIo::expected_report(command);
      if (report.has_level) report.level = std::round(command.level_pct * 255.0f / 100.0f) * 100.0f / 255.0f;
      return report;
    }
  } io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg; cfg.roles["luz"] = {"p/light"}; cfg.dimmable_outputs = {"p/light"};
  room.configure(cfg); room.tick(cptest::at(10, 0), 0);
  OutputReport report; report.has_on = true; report.on = true; report.has_level = true; report.level = 70;
  room.on_device_report("p/light", report, cptest::at(10, 0), 100);
  room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  io.fail_dim = true; room.tick(cptest::at(10, 0), 1000); CHECK(!has_dim(io));
  io.fail_dim = false; room.tick(cptest::at(10, 0), 2000); dim_is(io, 10);
  const auto count = io.sent.size();
  report.level = 26.0f * 100.0f / 255.0f;
  room.on_device_report("p/light", report, cptest::at(10, 0), 2500);
  room.tick(cptest::at(10, 0), 3000); CHECK_EQ(io.sent.size(), count);
  room.set_shortcut("", "", {}, 4000);
  io.fail_dim = true; room.tick(cptest::at(10, 0), 4000); CHECK_EQ(io.sent.size(), count);
  io.fail_dim = false; room.tick(cptest::at(10, 0), 5000); dim_is(io, 70);
}

TEST_CASE("atajos Room: nivel no prende luces apagadas ni se manda a un switch del rol luz") {
  ShortcutRoom b;
  b.tick(0, 2); b.state("p/light", false, 100); b.io.sent.clear();
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000, 2); CHECK(!has_dim(b.io));
  b.stop(2000); b.tick(2000, 2); CHECK(!has_dim(b.io));
  b.cfg.dimmable_outputs.clear(); b.room.configure(b.cfg);
  b.tick(3000); b.state("p/light", true, 3100); b.io.sent.clear();
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 4000);
  b.tick(4000); CHECK(!has_dim(b.io));
}

TEST_CASE("atajos Room: nivel y restauracion respetan el apagado de la automatizacion") {
  ShortcutRoom b;
  b.tick(0, 23, 59); b.level(60, 100);
  b.room.set_shortcut("tenue", "Tenue", {{"luz", "level", 10}}, 1000);
  b.tick(1000, 23, 59); dim_is(b.io, 10); b.io.sent.clear();
  b.room.tick(cptest::at(0, 0, 0, 1), 60000);
  switch_is(b.io, "p/light", false); CHECK(!has_dim(b.io));
  b.stop(61000); b.room.tick(cptest::at(0, 0, 1, 1), 61000);
  CHECK(!has_dim(b.io));
}

TEST_CASE("atajos Room: ventilacion base pierde ante manual y regla con duracion y vuelve sola") {
  ShortcutRoom b;
  Action off; off.output = "p/fan"; off.on = false; off.duration_ms = 60000;
  b.cfg.rules = {timed_action(off)}; b.room.configure(b.cfg);
  b.tick(0); switch_is(b.io, "p/fan", true);
  b.tick(60000, 10, 1); switch_is(b.io, "p/fan", false); b.state("p/fan", false, 60000);
  b.room.manual("p/fan", true, 61000); b.tick(61000, 10, 1, 1);
  switch_is(b.io, "p/fan", true);
  b.room.manual_release("p/fan"); b.tick(62000, 10, 1, 2);
  switch_is(b.io, "p/fan", false); b.state("p/fan", false, 62000);
  b.tick(120000, 10, 2); switch_is(b.io, "p/fan", true);
}

TEST_CASE("atajos Room: ventilacion reafirma ON si el equipo informa OFF") {
  ShortcutRoom b;
  b.tick(0); b.io.sent.clear(); b.state("p/fan", false, 1000);
  b.tick(1000); CHECK(b.io.to("p/fan").empty());
  b.tick(6000); switch_is(b.io, "p/fan", true);
}

TEST_CASE("atajos Room: CO2 sin extractor inyecta con luz y sensor validos; asignado conserva barrera") {
  ShortcutRoom b;
  b.cfg.roles["co2_valvula"] = {"p/gas"};
  ControllerConfig controller;
  controller.id = "co2"; controller.variable = Variable::CO2;
  controller.source = {SourceOp::SINGLE, {"sensor"}};
  controller.targets = {{"vege", {1200, 1200}}}; controller.band = 100;
  controller.outputs = {{"co2_valvula", Direction::RAISES}};
  b.cfg.controllers = {controller}; b.room.configure(b.cfg);
  b.tick(0); b.state("p/light", true, 100); b.state("p/gas", false, 100);
  b.room.on_sensor("sensor/co2", 600, 100); b.tick(1000);
  switch_is(b.io, "p/gas", true);
  CHECK(b.room.controller_steps()[0].why == ControllerWhy::DEMAND);
  b.cfg.roles["extractor"] = {"p/exhaust"}; b.room.configure(b.cfg); b.tick(2000);
  switch_is(b.io, "p/gas", false);
  CHECK(b.room.controller_steps()[0].why == ControllerWhy::CO2_EXHAUST);
  b.state("p/gas", false, 2500); b.state("p/exhaust", false, 2500); b.tick(3000);
  switch_is(b.io, "p/gas", true);
  b.state("p/exhaust", true, 3500); b.tick(4000);
  switch_is(b.io, "p/gas", false);
}

TEST_CASE("atajos Room: prender extractor que baja CO2 no lo confunde con un inyector") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles["extractor"] = {"p/exhaust"};
  ControllerConfig controller;
  controller.id = "co2"; controller.variable = Variable::CO2;
  controller.outputs = {{"extractor", Direction::LOWERS}};
  cfg.controllers = {controller};
  room.configure(cfg);
  room.set_shortcut("aire", "Aire", {{"extractor", "on"}}, 0);
  room.tick(cptest::at(2, 0), 0);
  switch_is(io, "p/exhaust", true);
}
