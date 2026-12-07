// Políticas de configuración sin Master ni Store; cada familia conserva sus efectos.
#include "harness.h"
#include "master_internal.h"
using namespace cp;
using namespace cp::detail;
namespace {
struct RulesEffects : RulesConfigurationEffects {
  std::vector<std::string> trace;
  void persist_rules() override { trace.push_back("rules"); }
  void apply() override { trace.push_back("apply"); }
};
struct TasksEffects : TasksConfigurationEffects {
  bool saved{true}; size_t writes{0}; std::vector<SavedTask> seen;
  const std::vector<SavedTask> &tasks;
  explicit TasksEffects(const std::vector<SavedTask> &value) : tasks(value) {}
  bool persist_tasks() override { ++writes; seen = tasks; return saved; }
};
struct ShortcutsEffects : ShortcutsConfigurationEffects {
  size_t writes{0};
  void persist_shortcuts() override { ++writes; }
};
JsonDocument parse(const char *s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
}
TEST_CASE("automation config policy: reglas validan referencias y riego antes de mutar") {
  std::vector<Rule> rules; bool factory = true; RulesEffects effects; PhaseTable phases;
  for (const char *bad : {R"({"rules":[{"id":"r","when":{"kind":"every","minutes":1},"do":[{"kind":"irrigate","zone":1}]}]})",
      R"({"rules":[{"id":"r","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"ausente","on":true}]}]})"}) {
    auto req = parse(bad);
    CHECK_EQ(update_rules(req.as<JsonObjectConst>(), rules, factory, {}, phases, {}, effects).status, 400);
    CHECK(rules.empty()); CHECK(factory); CHECK(effects.trace.empty());
  }
  auto req = parse(R"({"rules":[{"id":"r","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"p/pump","on":true}]}]})");
  CHECK_EQ(update_rules(req.as<JsonObjectConst>(), rules, factory, {}, phases, [] { ConfigurationCatalog c; c.outputs.insert("p/pump"); c.irrigation_outputs = {"p/pump"}; return c; }(), effects).status, 400);
  CHECK(effects.trace.empty()); CHECK(factory);
  CHECK_EQ(update_rules(req.as<JsonObjectConst>(), rules, factory, {}, phases, [] { ConfigurationCatalog c; c.outputs.insert("p/pump"); return c; }(), effects).status, 200);
  CHECK(!factory); CHECK_EQ(rules.size(), 1U); CHECK_EQ(effects.trace.size(), 2U);
  CHECK_EQ(effects.trace[0], "rules"); CHECK_EQ(effects.trace[1], "apply");
  effects.trace.clear();
  req = parse(R"({"id":"r","on":"false"})");
  CHECK_EQ(enable_rule(req.as<JsonObjectConst>(), rules, {}, phases, {}, effects).status, 400); CHECK(rules[0].enabled);
  req = parse(R"({"id":"ausente","on":false})");
  CHECK_EQ(enable_rule(req.as<JsonObjectConst>(), rules, {}, phases, {}, effects).status, 404); CHECK(effects.trace.empty());
  req["id"] = "r";
  CHECK_EQ(enable_rule(req.as<JsonObjectConst>(), rules, {}, phases, {}, effects).status, 200); CHECK(!rules[0].enabled);
  CHECK_EQ(effects.trace.size(), 2U); CHECK_EQ(effects.trace[0], "rules"); CHECK_EQ(effects.trace[1], "apply");
}
TEST_CASE("automation config policy: tareas validan y restauran RAM si persistir falla") {
  std::vector<SavedTask> tasks; TasksEffects effects(tasks);
  auto req = parse(R"({"tasks":[{"id":"t","name":"Revisar","path":"manual","body":{"output":"p/fan","on":false}}]})");
  CHECK_EQ(update_tasks(req.as<JsonObjectConst>(), tasks, effects).status, 200);
  CHECK_EQ(tasks.size(), 1U); CHECK_EQ(effects.writes, 1U);
  auto invalid = parse(R"({"tasks":false})");
  CHECK_EQ(update_tasks(invalid.as<JsonObjectConst>(), tasks, effects).status, 400);
  CHECK_EQ(effects.writes, 1U); CHECK_EQ(tasks.size(), 1U);
  req["tasks"][0]["body"]["on"] = true; effects.saved = false;
  auto result = update_tasks(req.as<JsonObjectConst>(), tasks, effects);
  CHECK_EQ(result.status, 503); CHECK_EQ(result.error, "no se pudieron guardar las tareas");
  CHECK_EQ(effects.writes, 2U); CHECK(effects.seen[0].body_json.find("true") != std::string::npos); CHECK(tasks[0].body_json.find("false") != std::string::npos);
}
TEST_CASE("automation config policy: atajos solo guardan definiciones y toleran destinos ausentes") {
  std::vector<SavedShortcut> shortcuts; ShortcutsEffects effects;
  auto req = parse(R"({"shortcuts":[{"id":"s","name":"Pausa","minutes":5,"actions":[{"target":"luz","do":"level","percent":30}]}]})");
  CHECK_EQ(update_shortcuts(req.as<JsonObjectConst>(), shortcuts, effects).status, 200);
  CHECK_EQ(shortcuts.size(), 1U); CHECK_EQ(effects.writes, 1U);
  req["shortcuts"][0]["minutes"] = 0;
  CHECK_EQ(update_shortcuts(req.as<JsonObjectConst>(), shortcuts, effects).status, 400);
  CHECK_EQ(shortcuts[0].minutes, 5); CHECK_EQ(effects.writes, 1U);
}
