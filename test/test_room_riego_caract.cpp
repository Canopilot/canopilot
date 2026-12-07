#include "harness.h"
#include "room_sim.h"

using namespace cp;
using namespace cptest;

TEST_CASE("Room riego: el atajo pausa rechaza pedidos manuales y al quitarlo los admite") {
  Sim sim;
  sim.room.configure(irrigation_room());
  sim.start_at(9 * H);

  CHECK(!sim.room.irrigation_paused());
  sim.room.set_shortcut("pausa", "Pausar riego", {{"riego", "off"}}, sim.ms());
  CHECK(sim.room.irrigation_paused());
  CHECK(!sim.room.irrigate_manual(1, 60000));
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("idle"));
  CHECK_EQ(sim.room.irrigation().queued(), 0U);

  sim.room.set_shortcut("", "", {}, sim.ms());
  CHECK(!sim.room.irrigation_paused());
  CHECK(sim.room.irrigate_manual(1, 60000));
  sim.run_until(9 * H + 1);
  const auto valve = sim.io.to("riego1/zona1");
  CHECK_EQ(valve.size(), 1U);
  if (!valve.empty()) CHECK(valve.back().on);
}
