#include <string>

#include "harness.h"
#include "room.h"
#include "room_sim.h"

using namespace cp;

namespace {

Rule at_ten(Action action, const std::string &id = "reloj") {
  Rule rule;
  rule.id = id;
  rule.trigger.kind = TriggerKind::TIME_OF_DAY;
  rule.trigger.minute_of_day = 10 * 60;
  rule.actions = {action};
  return rule;
}

// El aire no es salida de un ambiente (lo maneja la página Aire). El orden del tick se caracteriza
// igual con un extractor que baja la temperatura; la clave "ir/aire" queda como nombre.
ControllerConfig air_controller() {
  ControllerConfig c;
  c.id = "aire";
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima"}};
  c.targets = {{"vege", {25.0f, 25.0f}}};
  c.band = 2.0f;
  c.outputs = {{"extractor", Direction::LOWERS}};
  return c;
}

RoomConfig room_with_air() {
  RoomConfig cfg;
  cfg.roles = {{"extractor", {"ir/aire"}}};
  cfg.controllers = {air_controller()};
  return cfg;
}

}  // namespace

TEST_CASE("Room::tick: una regla horaria cambia el objetivo antes de evaluar el aire y el riego avanza") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg = room_with_air();
  cfg.irrigation = cptest::irrigation_room().irrigation;
  Action set_target;
  set_target.kind = ActionKind::SET_TARGET;
  set_target.controller = "aire";
  set_target.day = 40.0f;
  set_target.night = 40.0f;
  cfg.rules = {at_ten(set_target)};
  room.configure(cfg);

  room.on_sensor("clima/temp", 35.0f, 0);
  room.tick(cptest::at(9, 59, 59), 0);
  CHECK(room.arbiter().has_claim("ir/aire", Owner::CONTROLLER, "controlador:aire"));

  CHECK(room.irrigate_manual(1, 60000));
  room.tick(cptest::at(10, 0), 1000);

  CHECK_EQ(room.controller_steps().size(), 1U);
  if (!room.controller_steps().empty())
    CHECK_EQ(room.controller_steps()[0].target, 40.0f);
  // conducta actual: el controlador conserva su claim (con el nuevo objetivo decide en el mismo claim).
  CHECK(room.arbiter().has_claim("ir/aire", Owner::CONTROLLER, "controlador:aire"));
  CHECK(room.irrigation().stage() != std::string("idle"));
  CHECK(!io.to("riego1/zona1").empty());
}

TEST_CASE("Room::tick: al vencer una regla el controlador puede reclamar la salida en ese tick") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg = room_with_air();
  Action turn_on;
  turn_on.kind = ActionKind::SWITCH;
  turn_on.output = "ir/aire";
  turn_on.on = true;
  turn_on.duration_ms = 2000;
  cfg.rules = {at_ten(turn_on)};
  room.configure(cfg);

  room.tick(cptest::at(9, 59, 59), 0);
  room.on_sensor("clima/temp", 35.0f, 1000);
  room.tick(cptest::at(10, 0), 1000);
  CHECK(room.arbiter().has_claim("ir/aire", Owner::RULE, "regla:reloj"));
  // conducta actual: el claim del controlador convive con el de la regla; manda la prioridad del árbitro.
  CHECK(room.arbiter().has_claim("ir/aire", Owner::CONTROLLER, "controlador:aire"));

  room.on_sensor("clima/temp", 35.0f, 2000);
  room.tick(cptest::at(10, 0, 1), 2000);
  CHECK(room.arbiter().has_claim("ir/aire", Owner::RULE, "regla:reloj"));

  room.on_sensor("clima/temp", 35.0f, 3000);
  room.tick(cptest::at(10, 0, 2), 3000);
  CHECK(!room.arbiter().has_claim("ir/aire", Owner::RULE, "regla:reloj"));
  CHECK(room.arbiter().has_claim("ir/aire", Owner::CONTROLLER, "controlador:aire"));
}

TEST_CASE("Room::tick: retroceder y volver a cruzar la hora no repite la regla del mismo día") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  Action turn_on;
  turn_on.kind = ActionKind::SWITCH;
  turn_on.output = "relay/out";
  turn_on.on = true;
  turn_on.duration_ms = 60000;
  cfg.rules = {at_ten(turn_on)};
  room.configure(cfg);

  room.tick(cptest::at(9, 59, 59), 0);
  room.tick(cptest::at(10, 0, 1), 1000);
  CHECK(room.arbiter().has_claim("relay/out", Owner::RULE, "regla:reloj"));
  const uint32_t fired_at = room.arbiter().resolve("relay/out").since_ms;

  room.tick(cptest::at(9, 0), 2000);
  room.tick(cptest::at(10, 0, 1), 3000);
  CHECK(room.arbiter().has_claim("relay/out", Owner::RULE, "regla:reloj"));
  CHECK_EQ(room.arbiter().resolve("relay/out").since_ms, fired_at);
}

TEST_CASE("Room::tick: sin hora en el primer tick, el controlador corre y la regla horaria se recupera") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg = room_with_air();
  Action turn_on;
  turn_on.kind = ActionKind::SWITCH;
  turn_on.output = "relay/out";
  turn_on.on = true;
  turn_on.duration_ms = 60000;
  cfg.rules = {at_ten(turn_on)};
  room.configure(cfg);

  room.on_sensor("clima/temp", 35.0f, 0);
  room.tick(cptest::no_time(), 0);
  CHECK(room.arbiter().has_claim("ir/aire", Owner::CONTROLLER, "controlador:aire"));
  CHECK(!room.arbiter().has_claim("relay/out", Owner::RULE, "regla:reloj"));

  room.on_sensor("clima/temp", 35.0f, 1000);
  room.tick(cptest::at(10, 1), 1000);
  CHECK(room.arbiter().has_claim("relay/out", Owner::RULE, "regla:reloj"));
  CHECK(room.arbiter().has_claim("ir/aire", Owner::CONTROLLER, "controlador:aire"));
}
