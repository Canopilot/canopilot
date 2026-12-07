// El aire que maneja el módulo Aire no es de ningún ambiente: siempre prendido, el master mueve la
// consigna. Un ambiente de temperatura con el rol aire no lo prende ni lo apaga.
#include <string>

#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {

bool alguna_orden(const cptest::FakeIo &io, const std::string &key) { return !io.to(key).empty(); }

RoomConfig cuarto_con_aire() {
  ControllerConfig c;
  c.id = "temp";
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {22.0f, 22.0f}}};
  c.band = 1.0f;
  c.outputs = {{"aire", Direction::LOWERS}};
  RoomConfig r;
  r.roles = {{"aire", {"aire/out"}}};
  r.controllers = {c};
  return r;
}

void calor(Room &r) {
  for (uint32_t ms = 0; ms <= 60000; ms += 1000) {
    r.on_sensor("clima1/temp", 30.0f, ms);
    r.tick(at(12, 0), ms);
  }
}

}  // namespace

TEST_CASE("aire del módulo: un ambiente de temperatura no lo prende ni lo apaga") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto_con_aire());
  r.set_aire_modulo("aire/out");
  calor(r);
  CHECK(!alguna_orden(io, "aire/out"));
}

// El aire se maneja sólo en la página Aire; un ambiente guardado con el rol aire carga sin efecto, haya módulo o no.
TEST_CASE("aire sin módulo: un ambiente guardado con el rol aire tampoco lo maneja") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto_con_aire());
  calor(r);
  CHECK(!alguna_orden(io, "aire/out"));
}

// Al soltar un manual ON (AUTO), el aire del módulo no se apaga por «sin dueño»: lo maneja el módulo.
TEST_CASE("aire del módulo: soltar el manual ON no lo apaga") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto_con_aire());
  r.set_aire_modulo("aire/out");
  r.manual("aire/out", true, 1000);
  r.tick(at(12, 0), 2000);
  r.on_device_state("aire/out", true, at(12, 0), 2500);
  CHECK(!io.to("aire/out").empty() && io.to("aire/out").back().on);
  const size_t antes = io.to("aire/out").size();
  r.manual_release("aire/out");
  for (uint32_t ms = 3000; ms <= 120000; ms += 1000) {
    r.on_sensor("clima1/temp", 22.0f, ms);
    r.tick(at(12, 0), ms);
  }
  const auto v = io.to("aire/out");
  for (size_t i = antes; i < v.size(); ++i) CHECK(v[i].on);
}

// /state publica en `takes` lo que el ambiente toma de verdad; el aire del módulo no entra.
// Un rol aire guardado en un ambiente no toma nada, con módulo o sin él.
TEST_CASE("aire del módulo: no figura entre las salidas que toma el ambiente") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto_con_aire());
  const ControllerConfig cc = r.config().controllers[0];
  CHECK(r.outputs_taken(cc).empty());
  r.set_aire_modulo("aire/out");
  CHECK(r.outputs_taken(cc).empty());
}
