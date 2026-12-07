// Un controlador con `keys` en una salida sólo toma esas claves del rol; sin `keys`, todas (como siempre).
//
// source.points usa el punto de medición ("clima"); signal_key agrega la variable.
// El aire ya no es salida de un ambiente (lo maneja la página Aire); `keys` sigue valiendo para cualquier rol, así que estos casos corren sobre el rol extractor. Las claves conservan el nombre ir/aire_*.
#include <ArduinoJson.h>
#include <optional>
#include <string>
#include <vector>

#include "config_json.h"
#include "controller.h"
#include <set>
#include <utility>

#include "fakes.h"
#include "harness.h"
#include "master_internal.h"
#include "room.h"

using namespace cp;
using namespace cp::detail;

namespace {
constexpr const char *kViejo = "ir/aire_viejo";
constexpr const char *kNuevo = "ir/aire_nuevo";
constexpr const char *kClaimant = "controlador:salon";

// Controlador de temperatura que pide frio (LOWERS) sobre el rol "aire": 35 C contra objetivo 25 C.
ControllerConfig salon(std::optional<std::vector<std::string>> keys) {
  ControllerConfig c;
  c.id = "salon";
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima"}};
  c.targets = {{"vege", {25.0f, 25.0f}}};
  c.band = 4.0f;
  c.outputs = {{"extractor", Direction::LOWERS, keys}};
  return c;
}

RoomConfig cuarto(std::optional<std::vector<std::string>> keys) {
  RoomConfig cfg;
  cfg.roles = {{"extractor", {kViejo, kNuevo}}};
  cfg.controllers = {salon(keys)};
  return cfg;
}

void calor(cp::Room &room, uint32_t t) {
  room.on_sensor("clima/temp", 35.0f, t);
  room.tick(cptest::at(12, 0), t);
}
}  // namespace

TEST_CASE("keys: sin keys el controlador reclama todas las salidas de su rol") {
  cptest::FakeIo io;
  cp::Room room(&io, nullptr, nullptr);
  room.configure(cuarto(std::nullopt));
  calor(room, 0);
  CHECK(room.arbiter().has_claim(kViejo, Owner::CONTROLLER, kClaimant));
  CHECK(room.arbiter().has_claim(kNuevo, Owner::CONTROLLER, kClaimant));
}

TEST_CASE("keys: con keys el aire que no figura queda afuera del controlador") {
  cptest::FakeIo io;
  cp::Room room(&io, nullptr, nullptr);
  room.configure(cuarto(std::vector<std::string>{kViejo}));
  calor(room, 0);
  CHECK(room.arbiter().has_claim(kViejo, Owner::CONTROLLER, kClaimant));
  CHECK(!room.arbiter().has_claim(kNuevo, Owner::CONTROLLER, kClaimant));
}

TEST_CASE("keys: quitar una clave suelta el aire que el controlador ya reclamaba") {
  cptest::FakeIo io;
  cp::Room room(&io, nullptr, nullptr);
  room.configure(cuarto(std::nullopt));
  calor(room, 0);
  CHECK(room.arbiter().has_claim(kNuevo, Owner::CONTROLLER, kClaimant));
  room.configure(cuarto(std::vector<std::string>{kViejo}));
  calor(room, 1000);
  CHECK(room.arbiter().has_claim(kViejo, Owner::CONTROLLER, kClaimant));
  CHECK(!room.arbiter().has_claim(kNuevo, Owner::CONTROLLER, kClaimant));
}

TEST_CASE("keys: se leen y se escriben ida y vuelta; una lista mal formada se rechaza") {
  const char *con_keys = R"({"controllers":[{"id":"salon","variable":"temp","source":{"op":"single","points":["clima/temp"]},"targets":[{"phase":"vege","day":25,"night":25}],"band":4,"outputs":[{"role":"extractor","direction":"lowers","keys":["ir/aire_viejo"]}]}]})";
  JsonDocument d;
  CHECK(!deserializeJson(d, con_keys));
  std::vector<ControllerConfig> list;
  std::string error;
  CHECK(read_controllers(d.as<JsonObjectConst>(), list, error));
  CHECK(list.size() == 1);
  CHECK(list[0].outputs[0].keys.has_value());
  CHECK(list[0].outputs[0].keys.value() == std::vector<std::string>{"ir/aire_viejo"});
  JsonDocument out;
  write_controllers(out.to<JsonObject>(), list);
  CHECK(out["controllers"][0]["outputs"][0]["keys"][0].as<std::string>() == std::string("ir/aire_viejo"));

  const char *mal = R"({"controllers":[{"id":"salon","variable":"temp","source":{"op":"single","points":["clima/temp"]},"targets":[{"phase":"vege","day":25,"night":25}],"band":4,"outputs":[{"role":"extractor","direction":"lowers","keys":"ir/aire_viejo"}]}]})";
  JsonDocument m;
  CHECK(!deserializeJson(m, mal));
  std::vector<ControllerConfig> rechazada;
  std::string error_mal;
  CHECK(!read_controllers(m.as<JsonObjectConst>(), rechazada, error_mal));
}

namespace {
struct SinEfectosApi : ClimateConfigurationEffects {
  void persist_phases() override {}
  void persist_controllers() override {}
  void apply() override {}
  bool archive_cycle(const std::vector<CycleEntry> &, const std::string &, const WallTime &) override { return true; }
};

ConfigurationCatalog catalogo(std::set<std::string> aires) {
  ConfigurationCatalog cat;
  cat.points["clima"] = {Variable::TEMP};
  cat.role_outputs["extractor"] = std::move(aires);
  return cat;
}

std::string pedido(const std::string &keys) {
  return R"({"controllers":[{"id":"salon","variable":"temp","source":{"op":"single","points":["clima"]},"targets":[{"phase":"vege","day":25,"night":25}],"band":4,"outputs":[{"role":"extractor","direction":"lowers","keys":)" +
         keys + "}]}]}";
}
}  // namespace

TEST_CASE("keys: la API rechaza una clave que no es salida del rol, y conserva la que ya tenia") {
  SinEfectosApi efectos;
  Room room(nullptr, nullptr, nullptr);
  std::vector<Rule> rules;
  const auto cat = catalogo({kViejo});  // el rol "aire" sólo tiene kViejo confirmada; kNuevo todavía no existe
  std::vector<ControllerConfig> controllers;

  JsonDocument malo;
  CHECK(!deserializeJson(malo, pedido("[\"ir/aire_nuevo\"]").c_str()));
  CHECK_EQ(update_controllers(malo.as<JsonObjectConst>(), controllers, room.phases(), rules, false, cat, efectos).status,
           400);
  CHECK(controllers.empty());

  JsonDocument bueno;
  CHECK(!deserializeJson(bueno, pedido("[\"ir/aire_viejo\"]").c_str()));
  CHECK_EQ(update_controllers(bueno.as<JsonObjectConst>(), controllers, room.phases(), rules, false, cat, efectos).status,
           200);
  CHECK_EQ(controllers.size(), 1U);

  // kNuevo ya estaba guardada y el aire dejó de estar disponible: se conserva, no se rechaza.
  controllers[0].outputs[0].keys = std::vector<std::string>{kViejo, kNuevo};
  const auto sin_nuevo = catalogo({kViejo});
  JsonDocument conservado;
  CHECK(!deserializeJson(conservado, pedido("[\"ir/aire_viejo\",\"ir/aire_nuevo\"]").c_str()));
  CHECK_EQ(update_controllers(conservado.as<JsonObjectConst>(), controllers, room.phases(), rules, false, sin_nuevo,
                              efectos).status, 200);
}
