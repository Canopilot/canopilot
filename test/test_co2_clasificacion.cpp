#include <algorithm>
#include <string>
#include <vector>

#include "devices.h"
#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::H;
using cptest::Sim;

namespace {

constexpr char kValvula[] = "pot/valvula";
constexpr char kAlias[] = "pot/alias";
constexpr char kSufijo[] = "sala/co2";
constexpr char kSube[] = "extra/sube";
constexpr char kBaja[] = "clima/seco";
constexpr char kAliasNuevo[] = "pot/nueva";
constexpr char kSubeNuevo[] = "extra/nueva";

struct Fila {
  const char *salida;
  bool antes;
  bool despues;
};

constexpr Fila kFilas[] = {{kValvula, true, true},     {kAlias, true, false},
                           {kSufijo, true, true},      {kSube, true, false},
                           {kBaja, false, false},      {kAliasNuevo, false, true},
                           {kSubeNuevo, false, true}};

RoomConfig cuarto(bool reasignado) {
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.roles = {
      {"co2_valvula", {kValvula}},
      {"co2", {reasignado ? kAliasNuevo : kAlias}},
      {"ventilador", {reasignado ? kSubeNuevo : kSube}},
      {"deshumidificador", {kBaja}},
  };
  ControllerConfig co2;
  co2.id = "gas";
  co2.variable = Variable::CO2;
  co2.source = {SourceOp::SINGLE, {"gas"}};
  co2.outputs = {{"ventilador", Direction::RAISES}, {"deshumidificador", Direction::LOWERS}};
  co2.enabled = false;
  c.controllers = {co2};
  return c;
}

void publicar(Sim &s, float ppm) {
  s.room.on_sensor("gas/co2", ppm, s.ms(), s.wall());
  s.room.on_sensor("luz1/lux", 5000.0f, s.ms(), s.wall());
}

void comprobar(Sim &sim, bool reasignado) {
  sim.room.set_shortcut("pausa", "pausa", {{"co2", "off", 0}}, sim.ms());
  for (const auto &fila : kFilas) {
    const bool gas = reasignado ? fila.despues : fila.antes;
    CHECK_EQ(sim.room.is_co2_output(fila.salida), gas);
    CHECK_EQ(sim.room.output_paused(fila.salida), gas);
  }
  sim.room.set_shortcut("", "", {}, sim.ms());

  sim.each_second = [](Sim &s) { publicar(s, 800.0f); };
  sim.run_until(sim.s + 2);
  CHECK(!sim.room.co2_guard().blocked());
  const size_t inicio = sim.io.sent.size();
  for (const auto &fila : kFilas) sim.room.manual(fila.salida, true, sim.ms(), 20000);
  sim.run_until(sim.s + 1);
  for (const auto &fila : kFilas) {
    const auto cmd = std::find_if(sim.io.sent.begin() + inicio, sim.io.sent.end(), [&](const Command &c) {
      return c.output == fila.salida && c.kind == CommandKind::SWITCH && c.on;
    });
    CHECK(cmd != sim.io.sent.end());
    const bool gas = reasignado ? fila.despues : fila.antes;
    if (cmd != sim.io.sent.end()) CHECK_EQ(cmd->hw_max_s, gas ? 24u : 0u);  // 19 s restantes + 5 s de margen
    sim.room.manual_release(fila.salida);
  }

  sim.each_second = [](Sim &s) { publicar(s, 2500.0f); };
  sim.run_until(sim.s + 2);
  CHECK(sim.room.co2_guard().blocked());
  for (const auto &fila : kFilas) {
    Command cmd;
    cmd.output = fila.salida;
    cmd.on = true;
    const bool gas = reasignado ? fila.despues : fila.antes;
    CHECK_EQ(sim.room.command_allowed(cmd), !gas);
    cmd.on = false;
    CHECK(sim.room.command_allowed(cmd));
  }
}

}  // namespace

TEST_CASE("Room CO2: guardian, tope y atajo coinciden") {
  CHECK(known_output_role("co2"));
  CHECK(known_output_role("co2_valvula"));
  Sim sim;
  sim.room.configure(cuarto(false));
  sim.s = 10 * H;
  comprobar(sim, false);
  sim.room.configure(cuarto(true));
  comprobar(sim, true);
}
