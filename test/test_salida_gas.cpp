// Una salida es de gas para todo o para nada. El rol «co2» (el vocabulario lo ofrece con el
// nombre «CO₂», y Equipos lo deja asignar con un sensor de CO2) y una clave «…/co2» ya contaban como gas para el
// tope de 5 min del manual y los atajos, pero no para el guardián ni para la lectura: con rol «co2» y sin ambiente
// de CO2, un manual abría el gas con 2500 ppm, sin lectura, con la puerta abierta o de noche.
#include <string>

#include "harness.h"
#include "room_sim.h"

using namespace cp;
using namespace cptest;

namespace {

const char *kValvula = "pot/co2";

RoomConfig sala_rol_co2() {
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.roles = {{"co2", {kValvula}}};
  return c;
}

struct Cuarto {
  Sim sim;
  float ppm;
  float lux{5000.0f};
  Cuarto(const RoomConfig &config, float ppm_) : ppm(ppm_) {
    sim.room.configure(config);
    sim.each_second = [this](Sim &s) {
      if (s.s % 5 != 0) return;
      s.room.on_sensor("luz1/lux", this->lux, s.ms(), s.wall());
      if (std::isfinite(this->ppm)) s.room.on_sensor("gas/co2", this->ppm, s.ms(), s.wall());
    };
    sim.start_at(10 * H);
    sim.run_until(10 * H + M);
  }
  // Pide la válvula a mano 60 s y dice si llegó a mandarse abierta.
  bool manual_abre() {
    const size_t antes = sim.io.to(kValvula).size();
    sim.room.manual(kValvula, true, sim.ms(), 60000);
    sim.run_until(sim.s + 30);
    const auto ordenes = sim.io.to(kValvula);
    bool abrio = false;
    for (size_t i = antes; i < ordenes.size(); i++) abrio = abrio || ordenes[i].on;
    sim.room.manual(kValvula, false, sim.ms(), 0);
    sim.run_until(sim.s + 5);
    return abrio;
  }
};

}  // namespace

TEST_CASE("gas: con rol co2 y 2500 ppm el manual no abre y el guardián bloquea") {
  Cuarto c(sala_rol_co2(), 2500.0f);
  CHECK(!c.manual_abre());
  CHECK(c.sim.room.co2_guard().has(Co2Block::HIGH));
  // Control: con 800 ppm, de día, abre a mano.
  Cuarto ok(sala_rol_co2(), 800.0f);
  CHECK(ok.manual_abre());
}

TEST_CASE("gas: con rol co2 y sin lectura de CO2 el manual no abre") {
  Cuarto c(sala_rol_co2(), NAN);
  CHECK(!c.manual_abre());
}

TEST_CASE("gas: con rol co2 y las luces apagadas el manual no abre") {
  Cuarto c(sala_rol_co2(), 800.0f);
  c.lux = 0.0f;
  c.sim.run_until(c.sim.s + 2 * M);
  CHECK(!c.manual_abre());
}

TEST_CASE("gas: una salida de gas por un rol propio, con la tilde sin dueño destildada, se apaga igual") {
  // Un ambiente de CO2 que sube con un rol que el master no conoce (el usuario elige «sube»), y esa salida con
  // «Apagar si queda prendida sin dueño» destildado: el nodo la informa prendida y nadie la pide.
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.roles = {{"gas2", {"pot/gas2"}}};
  ControllerConfig co2;
  co2.id = "co2";
  co2.variable = Variable::CO2;
  co2.source = {SourceOp::SINGLE, {"gas"}};
  co2.targets = {{"vege", {1200, 1200}}};
  co2.band = 100;
  co2.outputs = {{"gas2", Direction::RAISES}};
  co2.enabled = false;  // apagado: nadie la pide
  c.controllers = {co2};
  c.sin_apagado_sin_dueno = {"pot/gas2"};
  Cuarto cuarto(c, 800.0f);
  OutputReport report;
  report.has_on = true;
  report.on = true;
  cuarto.sim.room.on_device_report("pot/gas2", report, cuarto.sim.wall(), cuarto.sim.ms());
  cuarto.sim.run_until(cuarto.sim.s + 30);
  bool off = false;
  for (const auto &cmd : cuarto.sim.io.to("pot/gas2")) off = off || !cmd.on;
  CHECK(off);
}
