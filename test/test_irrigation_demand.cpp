// Riego sin bomba mandada (SISTEMA §5.6): bomba de demanda con presostato, o riego por gravedad.
// "Regar zona N por M min" es abrir su válvula M min: la bomba arranca sola cuando cae la presión.
#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

RoomConfig demand_room() {
  RoomConfig c;
  c.irrigation.zone_valves = {"riego1/zona1", "riego1/zona2"};
  c.irrigation.flow_key = "riego1/flujo";
  return c;
}

}  // namespace

TEST_CASE("riego sin bomba: regar zona N por M min cuenta desde que la válvula confirma abierta") {
  Sim sim;
  sim.room.configure(demand_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(10 * H + 10 * M);

  const int64_t on = sim.when("riego1/zona1", true);
  const int64_t off = sim.when("riego1/zona1", false);
  CHECK(on >= 0 && off >= 0);
  // La válvula confirma en el tick siguiente a la orden: los M min cuentan desde ahí.
  CHECK_EQ(off - on, 5 * M + 1);
  // Sólo la válvula: nada se manda a una salida vacía ni a otra zona.
  for (const auto &c : sim.io.sent)
    CHECK(c.output == "riego1/zona1");
  CHECK_EQ(sim.io.to("riego1/zona1").size(), 2U);
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("riego sin bomba: las zonas siguen siendo de a una, en cola") {
  Sim sim;
  sim.room.configure(demand_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 3 * 60 * 1000));
  CHECK(sim.room.irrigate_manual(2, 3 * 60 * 1000));
  sim.run_until(9 * H + 10 * M);
  CHECK(sim.when("riego1/zona2", true) >= sim.when("riego1/zona1", false));
  CHECK_EQ(sim.when("riego1/zona2", false) - sim.when("riego1/zona2", true), 3 * M + 1);
}

TEST_CASE("riego sin bomba: válvula abierta sin flujo a los 15 s avisa; con flujo no") {
  Sim dry;
  dry.room.configure(demand_room());
  dry.each_second = [](Sim &s) { s.room.on_sensor("riego1/flujo", 0.0f, s.ms()); };
  dry.start_at(8 * H);
  dry.room.irrigate_manual(2, 2 * 60 * 1000);
  const int64_t start = dry.s;
  dry.run_until(start + 14);
  CHECK_EQ(dry.notifier.texts.size(), 0U);
  dry.run_until(start + 17);
  CHECK_EQ(dry.notifier.texts.size(), 1U);
  if (!dry.notifier.texts.empty())
    CHECK(dry.notifier.texts[0].find("riego1/zona2") != std::string::npos);
  dry.run_until(start + 100);
  CHECK_EQ(dry.notifier.texts.size(), 1U);

  Sim wet;
  wet.room.configure(demand_room());
  wet.each_second = [](Sim &s) { s.room.on_sensor("riego1/flujo", s.room.irrigation().running() ? 1.0f : 0.0f, s.ms()); };
  wet.start_at(8 * H);
  wet.room.irrigate_manual(2, 2 * 60 * 1000);
  wet.run_until(8 * H + 3 * M);
  CHECK_EQ(wet.notifier.texts.size(), 0U);
}

TEST_CASE("riego sin bomba: parar corta la válvula en el acto y vacía la cola") {
  Sim sim;
  sim.room.configure(demand_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 10 * 60 * 1000));
  CHECK(sim.room.irrigate_manual(2, 10 * 60 * 1000));
  sim.run_until(9 * H + 60);
  sim.room.stop_irrigation();
  sim.run_until(9 * H + 70);
  const int64_t off = sim.when("riego1/zona1", false);
  CHECK(off >= 9 * H + 60 && off <= 9 * H + 62);
  CHECK(!sim.room.irrigation().running());
  CHECK_EQ(sim.when("riego1/zona2", true), -1);
}

// Lo mínimo: sólo una bomba, sin zonas (SISTEMA §5.6). "Regar zona 1" es prender la bomba M min, así la
// misma regla sigue valiendo el día que se le suma una válvula como zona 1.
namespace {

RoomConfig pump_only_room() {
  RoomConfig c;
  c.irrigation.pump = "riego1/bomba";
  c.irrigation.flow_key = "riego1/flujo";
  return c;
}

}  // namespace

TEST_CASE("riego sólo bomba: regar zona 1 por M min prende la bomba exactamente M min") {
  Sim sim;
  sim.room.configure(pump_only_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  CHECK(!sim.room.irrigate_manual(2, 60000));
  sim.run_until(10 * H + 10 * M);
  const int64_t on = sim.when("riego1/bomba", true);
  const int64_t off = sim.when("riego1/bomba", false);
  CHECK(on >= 0 && off >= 0);
  CHECK_EQ(off - on, 5 * M);
  for (const auto &c : sim.io.sent)
    CHECK(c.output == "riego1/bomba");
  CHECK_EQ(sim.io.to("riego1/bomba").size(), 2U);
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("riego sólo bomba: sin válvulas configuradas, la bomba a mano prende (no hay interlock que aplicar)") {
  Sim sim;
  sim.room.configure(pump_only_room());
  sim.start_at(10 * H);
  sim.room.manual("riego1/bomba", true, sim.ms());
  sim.run_until(10 * H + 5);
  CHECK(sim.when("riego1/bomba", true) >= 0);
}

TEST_CASE("riego sólo bomba: sin flujo a los 15 s avisa") {
  Sim dry;
  dry.room.configure(pump_only_room());
  dry.each_second = [](Sim &s) { s.room.on_sensor("riego1/flujo", 0.0f, s.ms()); };
  dry.start_at(8 * H);
  dry.room.irrigate_manual(1, 2 * 60 * 1000);
  const int64_t start = dry.s;
  dry.run_until(start + 13);
  CHECK_EQ(dry.notifier.texts.size(), 0U);
  dry.run_until(start + 17);
  CHECK_EQ(dry.notifier.texts.size(), 1U);
}

TEST_CASE("riego: sin bomba y sin válvulas no hay riego") {
  Sim sim;
  sim.room.configure(RoomConfig{});
  CHECK(!sim.room.irrigate_manual(1, 60000));
}
