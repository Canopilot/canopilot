// Presostato (CONTRATO): con el flag, el cuarto mantiene la bomba tomada ON y cada riego abre y cierra sólo su
// válvula. Apagarlo suelta la bomba y el riego vuelve a la secuencia de siempre: válvula, después bomba.
#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

RoomConfig presostato_room() {
  RoomConfig c = cptest::irrigation_room();
  c.irrigation.pressure_switch = true;
  return c;
}

}  // namespace

TEST_CASE("presostato: configurarlo prende la bomba sola, con causa presostato, y no la apaga el bloqueo") {
  Sim sim;
  sim.room.configure(presostato_room());
  sim.start_at(10 * H);
  sim.run_until(10 * H + 30);  // sin ninguna válvula abierta: el bloqueo bomba-sin-válvula no la puede apagar
  CHECK(sim.when("riego1/bomba", true) >= 0);
  CHECK(sim.cause_of("riego1/bomba", true) == "presostato");
  CHECK_EQ(sim.when("riego1/bomba", false), -1);
  CHECK_EQ(sim.io.to("riego1/bomba").size(), 1U);
}

TEST_CASE("presostato: un riego sólo abre y cierra la válvula, y dura lo pedido") {
  Sim sim;
  sim.room.configure(presostato_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(10 * H + 10 * M);

  const int64_t on = sim.when("riego1/zona1", true);
  const int64_t off = sim.when("riego1/zona1", false);
  CHECK(on >= 0 && off >= 0);
  // La válvula confirma en el tick siguiente a la orden: los M min cuentan desde ahí.
  CHECK_EQ(off - on, 5 * M + 1);
  // La bomba queda tomada desde antes: el riego no la manda ni una vez más.
  CHECK_EQ(sim.io.to("riego1/bomba").size(), 1U);
  CHECK_EQ(sim.io.to("riego1/zona1").size(), 2U);
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("presostato: flujo que se corta a mitad de riego cierra la válvula, deja la bomba y avisa (zona Z)") {
  Sim sim;
  sim.room.configure(presostato_room());
  // Hay flujo los primeros 30 s con la válvula abierta; después, en seco.
  int64_t wet_until = 0;
  sim.each_second = [&wet_until](Sim &s) {
    s.room.on_sensor("riego1/flujo", s.room.irrigation().running() && s.s < wet_until ? 1.0f : 0.0f, s.ms());
  };
  sim.start_at(10 * H);
  const int64_t start = sim.s;
  wet_until = start + 30;
  CHECK(sim.room.irrigate_manual(1, 2 * 60 * 1000));
  sim.run_until(start + 2 * M + 10);
  // Sin flujo desde el segundo 30: con el chequeo de 15 s seguidos la válvula se cierra antes del minuto 1.
  const int64_t off = sim.when("riego1/zona1", false);
  CHECK(off >= 0);
  CHECK(off < start + M);
  CHECK_EQ(sim.when("riego1/bomba", false), -1);  // la bomba la mantiene el cuarto
  bool warned = false;
  for (const auto &t : sim.notifier.texts)
    if (t.find("Sin flujo a mitad de riego (zona 1)") != std::string::npos) warned = true;
  CHECK(warned);
}

TEST_CASE("presostato: parar cierra la válvula y deja la bomba prendida") {
  Sim sim;
  sim.room.configure(presostato_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 10 * 60 * 1000));
  sim.run_until(9 * H + 60);
  sim.room.stop_irrigation();
  sim.run_until(9 * H + 70);

  const int64_t off = sim.when("riego1/zona1", false);
  CHECK(off >= 9 * H + 60 && off <= 9 * H + 62);
  CHECK(!sim.room.irrigation().running());
  CHECK(sim.when("riego1/bomba", true) >= 0);
  CHECK_EQ(sim.when("riego1/bomba", false), -1);
}

TEST_CASE("presostato: apagarlo suelta la bomba y el riego vuelve a válvula y después bomba, con 5 min en la bomba") {
  Sim sim;
  sim.room.configure(presostato_room());
  sim.start_at(10 * H);
  sim.run_until(10 * H + 10);
  CHECK(sim.when("riego1/bomba", true) >= 0);

  RoomConfig normal = presostato_room();
  normal.irrigation.pressure_switch = false;
  sim.room.configure(normal);
  sim.run_until(10 * H + 20);
  // Nadie la reclama: la bomba se apaga (primera orden OFF de la bomba).
  const int64_t released = sim.when("riego1/bomba", false);
  CHECK(released >= 10 * H + 10);

  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(10 * H + 20 + 10 * M);
  const int64_t valve_on = sim.when("riego1/zona1", true);
  const int64_t valve_off = sim.when("riego1/zona1", false);
  // Segunda orden ON y segunda OFF de la bomba: las del riego, sin presostato.
  const int64_t pump_on = sim.when("riego1/bomba", true, 1);
  const int64_t pump_off = sim.when("riego1/bomba", false, 1);
  CHECK(valve_on >= 0 && pump_on > valve_on);
  CHECK(pump_off > pump_on && valve_off > pump_off);
  CHECK_EQ(pump_off - pump_on, 5 * M);
}
