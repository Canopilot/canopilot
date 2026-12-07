#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::H;
using cptest::Sim;

namespace {

OutputView output_view(const Room &room, const std::string &key, uint32_t now_ms) {
  for (const auto &view : room.output_views(now_ms))
    if (view.key == key) return view;
  return OutputView{};
}

Rule at_time(const std::string &id, int32_t minute, Action action) {
  Rule rule;
  rule.id = id;
  rule.trigger.kind = TriggerKind::TIME_OF_DAY;
  rule.trigger.minute_of_day = minute;
  rule.actions.push_back(action);
  return rule;
}

Action switch_output(const std::string &output, bool on, uint32_t duration_ms = 0) {
  Action action;
  action.kind = ActionKind::SWITCH;
  action.output = output;
  action.on = on;
  action.duration_ms = duration_ms;
  return action;
}

}  // namespace

TEST_CASE("manual: dos salidas simultaneas, con plazo y sin plazo") {
  Sim sim;
  sim.room.manual("p/con_plazo", true, 0, 1000);
  sim.room.manual("p/indefinida", true, 0);
  sim.room.tick(cptest::at(10, 0), 0);

  auto timed = output_view(sim.room, "p/con_plazo", 0);
  auto indefinite = output_view(sim.room, "p/indefinida", 0);
  CHECK(timed.manual);
  CHECK(timed.on);
  CHECK(timed.manual_remaining_ms == 1000);
  CHECK(indefinite.manual);
  CHECK(indefinite.on);
  CHECK(indefinite.manual_remaining_ms == -1);

  sim.room.tick(cptest::at(10, 0), 999);
  timed = output_view(sim.room, "p/con_plazo", 999);
  CHECK(timed.manual);
  CHECK(timed.manual_remaining_ms == 1);

  sim.room.tick(cptest::at(10, 0), 1000);
  timed = output_view(sim.room, "p/con_plazo", 1000);
  indefinite = output_view(sim.room, "p/indefinida", 1000);
  CHECK(!timed.manual);
  CHECK(indefinite.manual);
  CHECK(indefinite.manual_remaining_ms == -1);
}

TEST_CASE("manual: extender vencido falla; el claim se limpia en el tick") {
  Sim sim;
  sim.room.manual("p/out", true, 0, 1000);

  // conducta actual: manual_extend detecta el vencimiento por elapsed, pero el claim
  // sigue visible hasta que tick ejecuta Arbiter::expire.
  CHECK(sim.room.manual_extend("p/out", 1001, 1000) == ManualExtend::NO_TIMED_MANUAL);
  CHECK(output_view(sim.room, "p/out", 1001).manual);

  sim.room.tick(cptest::at(10, 0), 1001);
  CHECK(!output_view(sim.room, "p/out", 1001).manual);
}

TEST_CASE("manual: conflicto con regla temporizada; al soltar vuelve a mandar la regla") {
  Sim sim;
  RoomConfig config;
  config.rules.push_back(at_time("apagar", 10 * 60, switch_output("p/out", false, 60 * 1000)));
  sim.room.configure(config);
  sim.start_at(10 * H - 1);
  sim.run_until(10 * H);
  CHECK(output_view(sim.room, "p/out", sim.ms()).owner == "regla");
  CHECK(!output_view(sim.room, "p/out", sim.ms()).on);

  sim.room.manual("p/out", true, sim.ms());
  sim.room.tick(sim.wall(), sim.ms());
  CHECK(output_view(sim.room, "p/out", sim.ms()).manual);
  CHECK(output_view(sim.room, "p/out", sim.ms()).on);

  sim.room.manual_release("p/out");
  sim.room.tick(sim.wall(), sim.ms());
  const auto released = output_view(sim.room, "p/out", sim.ms());
  CHECK(!released.manual);
  CHECK(released.owner == "regla");
  CHECK(!released.on);
}
