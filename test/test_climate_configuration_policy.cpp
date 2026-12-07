// El límite de fases/controladores se prueba sin Master ni Store.
#include "harness.h"
#include "master_internal.h"
using namespace cp;
using namespace cp::detail;
namespace {
struct ClimateEffects : ClimateConfigurationEffects {
  std::vector<std::string> trace;
  bool archived{true};
  void persist_phases() override { trace.push_back("phases"); }
  void persist_controllers() override { trace.push_back("controllers"); }
  void apply() override { trace.push_back("apply"); }
  bool archive_cycle(const std::vector<CycleEntry> &, const std::string &, const WallTime &) override {
    trace.push_back("archive"); return archived;
  }
};
}
TEST_CASE("climate config policy: rechazos no producen efectos y controlador valido aplica") {
  Room room(nullptr, nullptr, nullptr); std::vector<ControllerConfig> controllers; std::vector<Rule> rules;
  ClimateEffects effects; JsonDocument req;
  CHECK(!deserializeJson(req, R"({"controllers":[{"id":"t","variable":"temp","enabled":true,"source":{"points":[]}}]})"));
  auto result = update_controllers(req.as<JsonObjectConst>(), controllers, room.phases(), rules, false, {}, effects);
  CHECK_EQ(result.status, 400); CHECK(controllers.empty()); CHECK(effects.trace.empty());
  req.clear(); req["controllers"].to<JsonArray>();
  result = update_controllers(req.as<JsonObjectConst>(), controllers, room.phases(), rules, false, {}, effects);
  CHECK_EQ(result.status, 200); CHECK_EQ(effects.trace.size(), 2U);
  CHECK_EQ(effects.trace[0], "controllers"); CHECK_EQ(effects.trace[1], "apply");
}
TEST_CASE("climate config policy: fase inexistente y archivo fallido no mutan") {
  Room room(nullptr, nullptr, nullptr); ClimateEffects effects; JsonDocument req;
  req["name"] = "no-existe";
  auto result = activate_phase(req.as<JsonObjectConst>(), room, {}, 1000, effects);
  CHECK_EQ(result.status, 404); CHECK(effects.trace.empty());
  req["name"] = "flora"; req["started_on"] = "2026-10-01"; req["new_cycle"] = true;
  effects.archived = false;
  result = activate_phase(req.as<JsonObjectConst>(), room, {}, 1000, effects);
  CHECK_EQ(result.status, 503); CHECK_EQ(room.phases().active().name, "vege");
  CHECK_EQ(effects.trace.size(), 1U); CHECK_EQ(effects.trace[0], "archive");
}

TEST_CASE("climate config policy: lista poda objetivos antes de persistir y aplicar") {
  Room room(nullptr, nullptr, nullptr); ClimateEffects effects;
  std::vector<ControllerConfig> controllers(1); std::vector<Rule> rules;
  controllers[0].id = "temperatura"; controllers[0].enabled = false;
  PhaseTarget target; target.phase = "flora"; target.target = {24, 20};
  controllers[0].targets.push_back(target);
  JsonDocument req; write_phases(req.to<JsonObject>(), room.phases());
  JsonArray list = req["phases"].as<JsonArray>();
  for (size_t i = 0; i < list.size(); ++i) if (list[i]["name"] == "flora") { list.remove(i); break; }
  const auto result = update_phases(req.as<JsonObjectConst>(), room, controllers, rules, {}, 1000, effects);
  CHECK_EQ(result.status, 200); CHECK(room.phases().find("flora") == nullptr);
  CHECK(controllers[0].targets.empty()); CHECK_EQ(effects.trace.size(), 3U);
  if (effects.trace.size() == 3) {
    CHECK_EQ(effects.trace[0], "phases"); CHECK_EQ(effects.trace[1], "controllers"); CHECK_EQ(effects.trace[2], "apply");
  }
}
TEST_CASE("climate config policy: programar cancelar y editar ciclo sin otros efectos") {
  PhaseTable phases; ClimateEffects effects; JsonDocument req;
  CHECK(!deserializeJson(req, R"({"name":"flora","on":"2026-10-16","at":"06:00"})"));
  WallTime wall; wall.valid = true; parse_phase_date("2026-10-15", wall.day); wall.sec_of_day = 10 * 3600;
  CHECK_EQ(schedule_phase(req.as<JsonObjectConst>(), phases, wall, effects).status, 200);
  CHECK_EQ(phases.scheduled_name(), "flora");
  req.clear(); req["scheduled"] = nullptr;
  CHECK_EQ(schedule_phase(req.as<JsonObjectConst>(), phases, {}, effects).status, 200);
  CHECK(phases.scheduled_name().empty());
  req.clear(); CHECK(!deserializeJson(req, R"({"entries":[{"phase":"vege","started_on":"2026-10-01"}]})"));
  CHECK_EQ(update_cycle(req.as<JsonObjectConst>(), phases, wall, effects).status, 200);
  CHECK_EQ(phases.active().started_on, "2026-10-01"); CHECK_EQ(phases.cycle().size(), 1U);
  CHECK_EQ(effects.trace.size(), 3U);
  for (const auto &entry : effects.trace) CHECK_EQ(entry, "phases");
}
