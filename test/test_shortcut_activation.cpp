// Activar un atajo aplica las acciones con salida y saltea las que no tienen; traba sólo pedir nivel
// a una luz de relé. Guardar acepta lo incompleto.
#include "fakes.h"
#include "harness.h"
#include "master_internal.h"
#include "room.h"

using namespace cp;
using namespace cp::detail;

namespace {
struct Fixture {
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};
  RoomConfig cfg;
  void configure() { room.configure(cfg); }
};
struct SaveEffects : ShortcutsConfigurationEffects {
  size_t writes{0};
  void persist_shortcuts() override { ++writes; }
};
JsonDocument parse(const char *s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
ShortcutAction accion(const char *target, const char *action, int percent = 0) {
  ShortcutAction a; a.target = target; a.action = action; a.percent = percent; return a;
}
std::vector<ShortcutAction> acciones(std::initializer_list<ShortcutAction> list) { return std::vector<ShortcutAction>(list); }
}  // namespace

TEST_CASE("atajo activable: sin equipos se activa y no hace nada") {
  Fixture f; f.configure();
  CHECK(f.room.shortcut_problem(acciones({accion("extractor", "on")})).empty());
  CHECK(f.room.shortcut_problem(acciones({accion("extractor", "off"), accion("ventilador", "off")})).empty());
  CHECK(f.room.shortcut_problem(acciones({accion("luz", "level", 30)})).empty());
}

TEST_CASE("atajo activable: extractor enlazado se activa con apagar y prender") {
  Fixture f;
  f.cfg.roles["extractor"] = {"p/fan"}; f.cfg.output_sources["p/fan"] = {"p", "switch/Fan"};
  f.configure();
  CHECK(f.room.shortcut_problem(acciones({accion("extractor", "off"), accion("extractor", "on")})).empty());
}

TEST_CASE("atajo activable: relé no acepta nivel y dimmer sí") {
  Fixture rele;
  rele.cfg.roles["luz"] = {"p/relay"}; rele.cfg.output_sources["p/relay"] = {"p", "switch/Relay"};
  rele.configure();
  CHECK(rele.room.shortcut_problem(acciones({accion("luz", "off")})).empty());
  const auto malo = rele.room.shortcut_problem(acciones({accion("luz", "level", 30)}));
  CHECK(malo.find("luz regulable") != std::string::npos);

  Fixture dim;
  dim.cfg.roles["luz"] = {"p/light"}; dim.cfg.output_sources["p/light"] = {"p", "light/Light"};
  dim.cfg.dimmable_outputs.insert("p/light");
  dim.configure();
  CHECK(dim.room.shortcut_problem(acciones({accion("luz", "level", 30)})).empty());
}

TEST_CASE("atajo activable: un destino sin salidas no traba, se aplica lo que hay") {
  Fixture f;
  f.cfg.roles["extractor"] = {"p/fan"}; f.cfg.output_sources["p/fan"] = {"p", "switch/Fan"};
  f.configure();
  // Fumigar en un cuarto sin ventilador: apaga el extractor y lo que falta no hace nada, sea apagar o prender.
  CHECK(f.room.shortcut_problem(acciones({accion("extractor", "off"), accion("ventilador", "off")})).empty());
  CHECK(f.room.shortcut_problem(acciones({accion("extractor", "off"), accion("ventilador", "on")})).empty());
  f.room.set_shortcut("fumigar", "Fumigar", acciones({accion("extractor", "off"), accion("ventilador", "off")}), 1000);
  CHECK(f.room.output_paused("p/fan"));
}

TEST_CASE("atajo incompleto: guardar lo acepta y conserva destino, accion y porcentaje") {
  SaveEffects effects; std::vector<SavedShortcut> shortcuts;
  auto req = parse(R"({"shortcuts":[{"id":"s","name":"Nivel","minutes":5,"actions":[{"target":"ventilador","do":"off"},{"target":"luz","do":"level","percent":30}]}]})");
  CHECK_EQ(update_shortcuts(req.as<JsonObjectConst>(), shortcuts, effects).status, 200);
  CHECK_EQ(effects.writes, 1U);
  CHECK_EQ(shortcuts.size(), 1U);
  CHECK_EQ(shortcuts[0].actions.size(), 2U);
  CHECK_EQ(shortcuts[0].actions[0].target, "ventilador"); CHECK_EQ(shortcuts[0].actions[0].action, "off");
  CHECK_EQ(shortcuts[0].actions[1].target, "luz"); CHECK_EQ(shortcuts[0].actions[1].action, "level");
  CHECK_EQ(shortcuts[0].actions[1].percent, 30);
}

TEST_CASE("atajo activo: guardar edita la lista sin tocar el activo; finalizarlo lo libera") {
  Fixture f;
  f.cfg.roles["extractor"] = {"p/fan"}; f.cfg.output_sources["p/fan"] = {"p", "switch/Fan"};
  f.cfg.roles["ventilador"] = {"p/vent"}; f.cfg.output_sources["p/vent"] = {"p", "switch/Vent"};
  f.configure();
  f.room.set_shortcut("fumigar", "Fumigar", acciones({accion("extractor", "off")}), 1000);
  CHECK(f.room.output_paused("p/fan"));
  CHECK(!f.room.output_paused("p/vent"));

  SaveEffects effects; std::vector<SavedShortcut> shortcuts;
  auto req = parse(R"({"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":30,"actions":[{"target":"ventilador","do":"off"}]}]})");
  CHECK_EQ(update_shortcuts(req.as<JsonObjectConst>(), shortcuts, effects).status, 200);
  CHECK(f.room.output_paused("p/fan"));
  CHECK(!f.room.output_paused("p/vent"));

  f.room.set_shortcut("", "", {}, 2000);
  CHECK(!f.room.output_paused("p/fan"));
}
