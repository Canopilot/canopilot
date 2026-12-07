#include <cmath>
#include <string>

#include "harness.h"
#include "room_sim.h"

using namespace cp;
using namespace cptest;

namespace {

constexpr const char *kValve = "gas/valve";

RoomConfig night_room(bool co2_night) {
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz/lux";
  c.roles = {{"co2_valvula", {kValve}}, {"extractor", {"fan/out"}}};
  ControllerConfig co2;
  co2.id = "co2";
  co2.variable = Variable::CO2;
  co2.source = {SourceOp::SINGLE, {"gas"}};
  co2.targets = {{"vege", {1200, 1200}}};
  co2.band = 100;
  co2.outputs = {{"co2_valvula", Direction::RAISES}};
  co2.pulse_ms = 20000;
  co2.wait_ms = 120000;
  co2.co2_night = co2_night;
  c.controllers = {co2};
  return c;
}

void readings(Sim &s, float lux = 0.0f, float ppm = 800.0f) {
  if (std::isfinite(lux)) s.room.on_sensor("luz/lux", lux, s.ms(), s.wall());
  if (std::isfinite(ppm)) s.room.on_sensor("gas/co2", ppm, s.ms(), s.wall());
  s.room.on_device_state("fan/out", false, s.wall(), s.ms());
}

void check_valve(const Sim &s, bool on, const std::string &cause = "") {
  const auto commands = s.io.to(kValve);
  CHECK(!commands.empty());
  if (commands.empty()) return;
  CHECK_EQ(commands.back().on, on);
  CHECK_EQ(commands.back().cause.substr(0, cause.size()), cause);
}

}  // namespace

TEST_CASE("Room co2_night: el pulso nocturno llega a la válvula sólo con la tilde") {
  for (const bool night : {false, true}) {
    Sim s;
    s.s = 2 * H;
    s.room.configure(night_room(night));
    readings(s);
    s.start_at(2 * H);
    CHECK(s.room.light().state() == LightState::OFF);
    CHECK(s.room.controller_steps()[0].why ==
          (night ? ControllerWhy::DEMAND : ControllerWhy::CO2_LIGHTS_OFF));
    check_valve(s, night);
  }
}

TEST_CASE("Room co2_night: manual conserva interlock sin tilde y con luz UNKNOWN") {
  for (const bool night : {false, true}) {
    for (const float lux : {0.0f, 5000.0f, NAN}) {
      Sim s;
      s.s = 2 * H;
      s.room.configure(night_room(night));
      readings(s, lux);
      s.room.manual(kValve, true, s.ms(), 60000);
      s.start_at(2 * H);
      const bool on = lux == 5000.0f || (night && lux == 0.0f);
      check_valve(s, on, on ? "manual" : "interlock CO2 (manual)");
      CHECK(!s.room.co2_guard().blocked());
      CHECK(s.room.co2_reading_block(s.ms()).empty());
    }
  }
}

TEST_CASE("Room CO2: perder la hora corta el gas incluso si la luz completa su franja") {
  for (const bool night : {false, true}) {
    Sim s;
    auto config = night_room(night);
    config.light_mode = LightMode::SCHEDULE;
    config.roles["luz"] = {"light/out"};
    s.room.configure(config);
    s.s = 12 * H;
    readings(s);
    s.room.on_device_state("light/out", true, s.wall(), s.ms());
    s.start_at(s.s);
    check_valve(s, true);
    s.time_valid = false;
    s.run_until(12 * H + 1);
    CHECK(s.room.light().state() == LightState::ON);
    CHECK_EQ(s.io.to("light/out").size(), 1U);
    check_valve(s, false);
  }
}

TEST_CASE("Room CO2: el apagado de seguridad con hora estimada diurna no habilita gas nocturno") {
  Sim s;
  auto config = night_room(true);
  config.light_mode = LightMode::SCHEDULE;
  config.roles["luz"] = {"light/out"};
  s.room.configure(config);
  s.est = true;
  s.s = 12 * H;
  readings(s);
  s.room.on_device_state("light/out", false, s.wall(), s.ms());
  s.start_at(s.s);
  check_valve(s, false);
}

TEST_CASE("Room CO2: la gracia de arranque con hora estimada nocturna inhibe el gas nocturno") {
  Sim s;
  auto config = night_room(true);
  config.light_mode = LightMode::SCHEDULE;
  config.roles["luz"] = {"light/out"};
  s.room.configure(config);
  s.est = true;
  s.s = 2 * H;
  s.each_second = [](Sim &x) { readings(x); };
  s.start_at(2 * H);
  s.run_until(2 * H + 59);
  for (const auto &command : s.io.to(kValve)) CHECK(!command.on);
  // Pasada la gracia el permiso nocturno con reloj estimado vuelve: la válvula abre en algún pulso siguiente.
  s.run_until(2 * H + 400);
  bool opened = false;
  for (const auto &command : s.io.to(kValve)) opened = opened || command.on;
  CHECK(opened);
}

TEST_CASE("Room co2_night: basta un controlador CO2 RAISES que gobierne esa salida por rol") {
  for (const int match : {0, 1, 2, 3}) {
    auto config = night_room(false);
    auto other = config.controllers[0];
    other.id = "otro";
    other.co2_night = true;
    other.outputs = {{"gas_aux", match == 1 ? Direction::LOWERS : Direction::RAISES}};
    if (match == 2) other.variable = Variable::TEMP;
    config.roles["gas_aux"] = {match == 0 ? "gas/otra" : kValve};
    config.controllers.push_back(other);
    Sim s;
    s.s = 2 * H;
    s.room.configure(config);
    readings(s);
    s.room.manual(kValve, true, s.ms(), 60000);
    s.start_at(2 * H);
    check_valve(s, match == 3, match == 3 ? "manual" : "interlock CO2 (manual)");
  }
}

TEST_CASE("Room co2_night: un rol RAISES distinto de co2_valvula también permite el pulso") {
  auto config = night_room(true);
  config.roles.erase("co2_valvula");
  config.roles["gas_aux"] = {kValve};
  config.controllers[0].outputs = {{"gas_aux", Direction::RAISES}};
  Sim s;
  s.s = 2 * H;
  s.room.configure(config);
  readings(s);
  s.start_at(2 * H);
  check_valve(s, true);
}

TEST_CASE("Room co2_night: conserva los cortes de extractor, lectura vigente, tope y guardián") {
  for (const int block : {0, 1, 2, 3, 4, 5}) {
    Sim s;
    s.s = 2 * H;
    s.room.configure(night_room(true));
    readings(s, 0.0f, block == 2 ? NAN : block == 4 || block == 5 ? 2100.0f : 800.0f);
    if (block == 0) s.room.on_device_state("fan/out", true, s.wall(), s.ms());
    if (block == 1) s.room.on_device_unknown("fan/out", s.ms());
    if (block == 3) s.s += 181;  // CO2 vencido; luz y extractor se renuevan.
    if (block == 5) {
      s.room.tick(s.wall(), s.ms());
      CHECK(s.room.co2_guard().has(Co2Block::HIGH));
      s.s++;
      s.room.on_sensor("gas/co2", 1950.0f, s.ms(), s.wall());  // bajo el tope, aún bloqueado por histéresis.
      s.room.on_device_state(kValve, false, s.wall(), s.ms());
      s.room.forget_sent(kValve);  // La nueva orden OFF debe mostrar la causa del manual bloqueado.
    }
    if (block >= 3) readings(s, 0.0f, NAN);
    s.room.manual(kValve, true, s.ms(), 60000);
    s.start_at(s.s);
    check_valve(s, false, block <= 1 ? "interlock CO2" : block <= 3 ? "sin lectura de CO2" : "bloqueo CO2");
  }
}
