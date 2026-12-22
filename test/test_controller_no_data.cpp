#include <algorithm>
#include <cmath>

#include "controller.h"
#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using namespace cptest;

namespace {
constexpr uint32_t kGraceMs = 60000;
constexpr const char *kOutput = "potencia/deshumidificador";

ControllerConfig climate() {
  ControllerConfig c;
  c.id = "vpd";
  c.variable = Variable::VPD;
  c.source = {SourceOp::SINGLE, {"clima"}};
  c.targets = {{"vege", {1.2f, 1.2f}}};
  c.band = 0.2f;
  c.outputs = {{"deshumidificador", Direction::RAISES}};
  return c;
}

RoomConfig climate_room() {
  RoomConfig c;
  c.roles = {{"deshumidificador", {kOutput}}};
  c.controllers = {climate()};
  return c;
}

struct Bench {
  SignalTable signals;
  PhaseTable phases;
  ControllerContext ctx(uint32_t now) {
    ControllerContext c;
    c.signals = &signals;
    c.phase = &phases.active();
    c.light = LightState::ON;
    c.now_ms = now;
    return c;
  }
  void reading(uint32_t now, float rh) {
    signals.set("clima/temp", 25.0f, now);
    signals.set("clima/rh", rh, now);
  }
};

// Ejecuta la lambda de producción: un OFF del master cambia el pedido, no el relé directamente.
uint32_t node_ms;
uint32_t millis() { return node_ms; }
struct Number { float state; };
struct Relay {
  bool on{false}, demand{false};
  bool is_reserved() const { return false; }
  bool is_on() const { return on; }
  bool may_be_on() const { return on; }  // este relé simulado siempre confirma
  bool requested() const { return demand; }
  uint32_t revision() const { return 0; }
  bool common_write(bool value) { on = value; return true; }
};
struct ProtectedOutput : FakeIo {
  Relay salida_rele;
  Number salida_min_prendido{300}, salida_max_prendido{0}, salida_min_apagado{0};
  Number salida_descanso{0}, salida_piso_apagado{0};
  bool salida_prendida{false}, salida_descansando{false};
  uint32_t salida_revision{0}, salida_ultimo_ms{0}, salida_en_estado_ms{0}, salida_rafaga_ms{0};
  bool send(const Command &cmd, std::string &error) override {
    FakeIo::send(cmd, error);
    if (cmd.output == kOutput && cmd.kind == CommandKind::SWITCH)
      salida_rele.demand = cmd.on;
    return true;
  }
  void tick(uint32_t now) {
    node_ms = now;
#define id(x) (x)
#include "salida-no-data.inc"
#undef id
  }
};
}  // namespace

TEST_CASE("sin dato: corte breve no emite demandas ni borra el estado VPD RAISES") {
  Bench b;
  Controller c(climate());
  b.reading(1000, 80.0f);
  CHECK(c.step(b.ctx(1000)).demands.front().on);
  b.reading(2000, NAN);
  auto s = c.step(b.ctx(2000));
  CHECK(s.demands.empty());
  CHECK(!s.no_data);
  s = c.step(b.ctx(2000 + kGraceMs - 1));
  CHECK(s.demands.empty());
  CHECK(!s.no_data);
  b.reading(2000 + kGraceMs - 1, 65.0f);  // VPD entre arranque y parada: conserva ON.
  s = c.step(b.ctx(2000 + kGraceMs - 1));
  CHECK(s.active);
  CHECK(s.demands.front().on);
}

TEST_CASE("sin dato: apaga y avisa a los 60 s continuos y recuperarse rearma el plazo") {
  Bench b;
  Controller c(climate());
  b.reading(0, 80.0f);
  CHECK(c.step(b.ctx(0)).demands.front().on);
  b.reading(1000, NAN);
  CHECK(c.step(b.ctx(1000)).demands.empty());
  const auto expired = c.step(b.ctx(1000 + kGraceMs));
  CHECK(expired.no_data);
  CHECK(expired.why == ControllerWhy::NO_DATA);
  CHECK_EQ(expired.demands.size(), 1U);
  CHECK(!expired.demands.front().on);
  b.reading(62000, 80.0f);
  CHECK(c.step(b.ctx(62000)).demands.front().on);
  b.reading(63000, NAN);
  CHECK(c.step(b.ctx(63000)).demands.empty());
  CHECK(!c.step(b.ctx(63000 + kGraceMs - 1)).no_data);
  CHECK(c.step(b.ctx(63000 + kGraceMs)).no_data);
}

TEST_CASE("sin dato: arranque sin fuente ni tabla espera desde su primer paso") {
  Bench b;
  Controller c(climate());
  auto ctx = b.ctx(5000);
  ctx.signals = nullptr;
  CHECK(c.step(ctx).demands.empty());
  ctx.now_ms += kGraceMs - 1;
  CHECK(!c.step(ctx).no_data);
  ctx.now_ms++;
  CHECK(c.step(ctx).no_data);
}

TEST_CASE("sin dato: el plazo es un parametro del controlador") {
  Bench b;
  Controller c(climate(), 10000);
  CHECK(c.step(b.ctx(1000)).demands.empty());
  CHECK(!c.step(b.ctx(10999)).no_data);
  CHECK(c.step(b.ctx(11000)).no_data);
  Controller immediate(climate(), 0);
  CHECK(immediate.step(b.ctx(0)).no_data);
}

TEST_CASE("sin dato: el plazo cruza millis y sobrevive a reconfigurar") {
  Bench b;
  Controller c(climate());
  const uint32_t start = UINT32_MAX - 30000U;
  CHECK(c.step(b.ctx(start)).demands.empty());
  Controller reconfigured(climate());
  reconfigured.inherit_state(c);
  CHECK(!reconfigured.step(b.ctx(start + kGraceMs - 1)).no_data);
  CHECK(reconfigured.step(b.ctx(start + kGraceMs)).no_data);
}

TEST_CASE("sin dato: el vencimiento de SignalTable inicia la espera, no una lectura vigente") {
  Bench b;
  Controller c(climate());
  b.reading(0, 80.0f);
  CHECK(c.step(b.ctx(0)).demands.front().on);
  CHECK(c.step(b.ctx(kDefaultSignalMaxAgeMs)).active);
  const uint32_t invalid = kDefaultSignalMaxAgeMs + 1;
  CHECK(c.step(b.ctx(invalid)).demands.empty());
  CHECK(!c.step(b.ctx(invalid + kGraceMs - 1)).no_data);
  CHECK(c.step(b.ctx(invalid + kGraceMs)).no_data);
}

TEST_CASE("sin dato room: reinicio conserva ON y OFF observados sin mandar ordenes hasta el plazo") {
  for (bool observed_on : {false, true}) {
    FakeIo io;
    Room room(&io, nullptr, nullptr);
    room.configure(climate_room());
    room.on_device_state(kOutput, observed_on, at(10, 0), 5000);
    room.tick(at(10, 0), 5000);
    room.tick(at(10, 0, 59), 5000 + kGraceMs - 1);
    CHECK(io.to(kOutput).empty());
    CHECK(!room.alerts().active().count("sin-dato:vpd"));
    room.tick(at(10, 1), 5000 + kGraceMs);
    const auto commands = io.to(kOutput);
    CHECK_EQ(commands.size(), 1U);
    if (!commands.empty()) {
      CHECK(!commands.back().on);
      CHECK_EQ(commands.back().cause, std::string("controlador:vpd (no_data)"));
    }
    CHECK(room.alerts().active().count("sin-dato:vpd"));
  }
}

TEST_CASE("sin dato room: observacion tardia y reconfigurar no disparan sin dueno ni reinician el plazo") {
  FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(climate_room());
  room.tick(at(10, 0), 0);
  room.on_device_state(kOutput, true, at(10, 0, 20), 20000);
  room.tick(at(10, 0, 20), 20000);
  room.configure(climate_room());
  room.tick(at(10, 0, 59), kGraceMs - 1);
  CHECK(io.to(kOutput).empty());
  room.tick(at(10, 1), kGraceMs);
  CHECK_EQ(io.to(kOutput).size(), 1U);
  CHECK(!io.to(kOutput).back().on);
}

TEST_CASE("sin dato room: corte breve conserva la orden y no reafirma durante la espera") {
  FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(climate_room());
  room.on_sensor("clima/temp", 25.0f, 0);
  room.on_sensor("clima/rh", 80.0f, 0);
  room.tick(at(10, 0), 0);
  CHECK(io.to(kOutput).back().on);
  const size_t count = io.to(kOutput).size();
  room.on_sensor("clima/rh", NAN, 1000);
  // Un observado contradictorio normalmente dispara la reafirmación después de 15 s.
  room.on_device_state(kOutput, false, at(10, 0, 1), 1000);
  room.tick(at(10, 0, 1), 1000);
  room.tick(at(10, 0, 30), 30000);
  room.configure(climate_room());
  room.tick(at(10, 1), 60000);
  CHECK_EQ(io.to(kOutput).size(), count);
  room.on_sensor("clima/temp", 25.0f, 60000);
  room.on_sensor("clima/rh", 65.0f, 60000);
  room.tick(at(10, 1), 60000);
  CHECK(room.controller_steps().front().demands.front().on);
}

TEST_CASE("sin dato room: un OFF manual sigue disponible durante la espera") {
  FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(climate_room());
  room.on_device_state(kOutput, true, at(10, 0), 0);
  room.tick(at(10, 0), 0);
  room.manual(kOutput, false, 1000);
  room.tick(at(10, 0, 1), 1000);
  CHECK_EQ(io.to(kOutput).size(), 1U);
  CHECK_EQ(io.to(kOutput).back().cause, std::string("manual"));
  CHECK(!io.to(kOutput).back().on);
}

TEST_CASE("sin dato room: el OFF no_data respeta el minimo prendido real del nodo") {
  ProtectedOutput io;
  Room room(&io, nullptr, nullptr);
  room.configure(climate_room());
  room.on_sensor("clima/temp", 25.0f, 0);
  room.on_sensor("clima/rh", 80.0f, 0);
  room.tick(at(10, 0), 0);
  io.tick(0);
  CHECK(io.salida_rele.on);
  room.on_device_state(kOutput, true, at(10, 0), 0);
  room.on_sensor("clima/rh", NAN, 1000);
  room.tick(at(10, 0, 1), 1000);
  CHECK_EQ(io.to(kOutput).size(), 1U);  // todavía no hay OFF
  room.tick(at(10, 1, 1), 1000 + kGraceMs);
  CHECK(!io.to(kOutput).back().on);
  CHECK_EQ(io.to(kOutput).back().cause, std::string("controlador:vpd (no_data)"));
  io.tick(1000 + kGraceMs);
  CHECK(!io.salida_rele.demand);
  CHECK(io.salida_rele.on);
  io.tick(299999);
  CHECK(io.salida_rele.on);
  io.tick(300000);
  CHECK(!io.salida_rele.on);
}

// El CO2 no espera para cerrar la válvula, pero al arrancar el sensor tarda un par de segundos en dar su primer dato:
// eso no es una falla y no avisa.
namespace {
constexpr const char *kValve = "gas/valve";
RoomConfig co2_room() {
  ControllerConfig c;
  c.id = "co2";
  c.variable = Variable::CO2;
  c.source = {SourceOp::SINGLE, {"gas"}};
  c.targets = {{"vege", {1200.0f, 1200.0f}}};
  c.band = 100.0f;
  c.outputs = {{"co2_valvula", Direction::RAISES}};
  c.pulse_ms = 10000;
  c.wait_ms = 120000;
  c.co2_night = true;
  RoomConfig room;
  room.roles = {{"co2_valvula", {kValve}}};
  room.controllers = {c};
  return room;
}
int sin_dato(const FakeNotifier &n) {
  int count = 0;
  for (const auto &text : n.texts) count += text.find("sin dato válido") != std::string::npos;
  return count;
}
}  // namespace

TEST_CASE("sin dato co2: al arrancar, la espera del primer dato mantiene la válvula cerrada y no avisa") {
  FakeIo io;
  FakeNotifier notifier;
  Room room(&io, &notifier, nullptr);
  room.configure(co2_room());
  room.tick(at(10, 0), 0);
  room.tick(at(10, 0, 1), 1000);
  CHECK(room.controller_steps().front().no_data);
  CHECK(!room.controller_steps().front().demands.front().on);
  CHECK_EQ(sin_dato(notifier), 0);
  room.on_sensor("gas/co2", 1190.0f, 2000);
  room.tick(at(10, 0, 2), 2000);
  CHECK_EQ(sin_dato(notifier), 0);
  // Con el control ya andando, perder el dato avisa en el acto.
  room.on_sensor("gas/co2", NAN, 3000);
  room.tick(at(10, 0, 3), 3000);
  CHECK_EQ(sin_dato(notifier), 1);
}

TEST_CASE("sin dato co2: si el primer dato no llega en un minuto, avisa") {
  FakeIo io;
  FakeNotifier notifier;
  Room room(&io, &notifier, nullptr);
  room.configure(co2_room());
  for (uint32_t s = 0; s < kGraceMs / 1000U; s += 5) room.tick(at(10, 0, s), s * 1000U);
  CHECK_EQ(sin_dato(notifier), 0);
  room.tick(at(10, 1), kGraceMs);
  CHECK_EQ(sin_dato(notifier), 1);
}
