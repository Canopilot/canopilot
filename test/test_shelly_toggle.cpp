// Tope de hardware de los Shelly de riego y CO2 (`toggle_after`): el equipo se apaga solo si el master se cuelga.
#include <string>

#include "harness.h"
#include "room_sim.h"
#include "gateway.h"
#include "proto_shelly_tasmota.h"

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

const char *const kValvula = "riego1/zona1";
const char *const kBomba = "riego1/bomba";
const char *const kCo2 = "gas/valve";

// Riego, extractor y CO2 con lectura vigente (sin lectura el gas no abre ni a mano): el controlador queda quieto
// porque 1300 ppm está sobre su banda.
RoomConfig riego_con_extras() {
  RoomConfig c = cptest::irrigation_room();
  c.roles["deshumidificador"] = {"enchufe1/extractor"};
  c.roles["co2_valvula"] = {kCo2};
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  ControllerConfig co2;
  co2.id = "co2";
  co2.variable = Variable::CO2;
  co2.source = {SourceOp::SINGLE, {"gas"}};
  co2.targets = {{"vege", {1200, 1200}}};
  co2.band = 100;
  co2.outputs = {{"co2_valvula", Direction::RAISES}};
  co2.pulse_ms = 5000;
  co2.wait_ms = 120000;
  c.controllers = {co2};
  return c;
}

void leer_co2(Sim &s) {
  if (s.s % 5 == 0) {
    s.room.on_sensor("gas/co2", 1300.0f, s.ms(), s.wall());
    s.room.on_sensor("luz1/lux", 5000.0f, s.ms(), s.wall());
  }
}

// Último ON mandado a `out` (0 si no hubo).
const Command *last_on(const cptest::FakeIo &io, const std::string &out) {
  const Command *found = nullptr;
  for (const auto &c : io.sent)
    if (c.output == out && c.kind == CommandKind::SWITCH && c.on) found = &c;
  return found;
}

RoomConfig co2_con_pulso(uint32_t pulse_ms) {
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.roles = {{"co2_valvula", {kCo2}}};
  ControllerConfig co2;
  co2.id = "co2";
  co2.variable = Variable::CO2;
  co2.source = {SourceOp::SINGLE, {"gas"}};
  co2.targets = {{"vege", {1200, 1200}}};
  co2.band = 100;
  co2.outputs = {{"co2_valvula", Direction::RAISES}};
  co2.pulse_ms = pulse_ms;
  co2.wait_ms = 120000;
  c.controllers = {co2};
  return c;
}

}  // namespace

TEST_CASE("shelly toggle: la URL agrega toggle_after sólo con ON y tope > 0") {
  CHECK_EQ(shelly_set_url(0, true, 330), std::string("/rpc/Switch.Set?id=0&on=true&toggle_after=330"));
  CHECK_EQ(shelly_set_url(0, true, 0), std::string("/rpc/Switch.Set?id=0&on=true"));
  CHECK_EQ(shelly_set_url(0, false, 330), std::string("/rpc/Switch.Set?id=0&on=false"));
}

TEST_CASE("shelly toggle: el sondeo recupera el restante y sin hora usa la duracion completa") {
  const auto con_hora = parse_shelly_status(
      R"({"sys":{"unixtime":1050},"switch:0":{"output":true,"timer_type":"toggle_after","timer_started_at":1000,"timer_duration":300}})");
  CHECK_EQ(con_hora.size(), 1U);
  if (con_hora.size() == 1) CHECK_EQ(con_hora[0].toggle_after_left_ms.value_or(0), 250000U);
  const auto sin_hora = parse_shelly_status(
      R"({"switch:0":{"output":true,"timer_type":"toggle_after","timer_started_at":1000,"timer_duration":300}})");
  CHECK_EQ(sin_hora.size(), 1U);
  if (sin_hora.size() == 1) CHECK_EQ(sin_hora[0].toggle_after_left_ms.value_or(0), 300000U);
  const auto vencido = parse_shelly_status(
      R"({"sys":{"unixtime":1301},"switch:0":{"output":true,"timer_type":"toggle_after","timer_started_at":1000,"timer_duration":300}})");
  CHECK_EQ(vencido.size(), 1U);
  if (vencido.size() == 1) CHECK(!vencido[0].toggle_after_left_ms.has_value());
}

TEST_CASE("shelly toggle: sondeos vencidos o congelados no alargan la espera recuperada") {
  for (const bool congelado : {false, true}) {
    Sim sim;
    sim.room.configure(cptest::irrigation_room());
    DeviceRegistry reg;
    reg.add_manual(DriverKind::SHELLY, "127.0.0.1", "enchufe1");
    reg.confirm("enchufe1", "", "cuarto", "enchufe",
                {{"switch:0", kBomba, "bomba"}, {"switch:1", kValvula, "zona1"}});
    DeviceGateway gateway(&reg);
    const std::string status = R"({"sys":{"unixtime":1780000000},
      "switch:0":{"output":true,"timer_started_at":1779999870,"timer_duration":330,"timer_type":"toggle_after"},
      "switch:1":{"output":true}})";
    sim.s = 10 * H;
    const int64_t start = sim.s;
    gateway.on_shelly_status("enchufe1", status, sim.room, sim.wall(), sim.ms());
    sim.room.tick(sim.wall(), sim.ms());
    const int64_t vence = start + 200 + static_cast<int64_t>(kPumpTimerGraceMs / 1000);  // plazo + margen
    for (sim.s += 1; sim.s < vence; ++sim.s) {
      if (congelado && sim.s % 10 == 0)
        gateway.on_shelly_status("enchufe1", status, sim.room, sim.wall(), sim.ms());
      if (!congelado && sim.s == start + 1)
        gateway.on_shelly_status("enchufe1", R"({"sys":{"unixtime":1780000330},
          "switch:0":{"output":true,"timer_started_at":1779999870,"timer_duration":330}})",
          sim.room, sim.wall(), sim.ms());
      sim.room.tick(sim.wall(), sim.ms());
    }
    CHECK(sim.io.to(kValvula).empty());
    sim.room.tick(sim.wall(), sim.ms());
    CHECK_EQ(sim.when(kValvula, false), vence);
  }
}

TEST_CASE("shelly toggle: sin unixtime usa la duracion completa de toggle_after") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  DeviceRegistry reg;
  reg.add_manual(DriverKind::SHELLY, "127.0.0.1", "enchufe1");
  reg.confirm("enchufe1", "", "cuarto", "enchufe",
              {{"switch:0", kBomba, "bomba"}, {"switch:1", kValvula, "zona1"}});
  DeviceGateway gateway(&reg);
  sim.s = 10 * H;
  const int64_t start = sim.s;
  const std::string status = R"({"sys":{"unixtime":0},
    "switch:0":{"output":true,"timer_started_at":1779999870,"timer_duration":330,"timer_type":"toggle_after"},
    "switch:1":{"output":true}})";
  const int64_t vence = start + 330 + static_cast<int64_t>(kPumpTimerGraceMs / 1000);  // plazo + margen
  for (; sim.s < vence; ++sim.s) {
    if (sim.s % 10 == 0) gateway.on_shelly_status("enchufe1", status, sim.room, sim.wall(), sim.ms());
    sim.room.tick(sim.wall(), sim.ms());
  }
  CHECK_EQ(sim.when(kBomba, false), start);
  CHECK(sim.io.to(kValvula).empty());
  sim.room.tick(sim.wall(), sim.ms());
  CHECK_EQ(sim.when(kValvula, false), vence);
}

TEST_CASE("shelly toggle: el gateway arma la URL con el tope de la orden") {
  DeviceRegistry reg;
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  reg.confirm("enchufe1", "", "cuarto", "enchufe", {{"switch:0", "enchufe1/valvula", "zona1"}});
  DeviceGateway gw(&reg);
  HttpRequest r;
  Command sw;
  sw.output = "enchufe1/valvula";
  sw.on = true;
  sw.hw_max_s = 330;
  CHECK(gw.build_command(sw, r));
  CHECK_EQ(r.path, std::string("/rpc/Switch.Set?id=0&on=true&toggle_after=330"));
  sw.hw_max_s = 0;
  CHECK(gw.build_command(sw, r));
  CHECK_EQ(r.path, std::string("/rpc/Switch.Set?id=0&on=true"));
  sw.on = false;
  sw.hw_max_s = 330;
  CHECK(gw.build_command(sw, r));
  CHECK_EQ(r.path, std::string("/rpc/Switch.Set?id=0&on=false"));
}

TEST_CASE("shelly toggle: sólo Shelly y Tasmota aplican por su cuenta el tope de la orden") {
  DeviceRegistry reg;
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  reg.confirm("enchufe1", "", "cuarto", "enchufe", {{"switch:0", "enchufe1/bomba", "bomba"}});
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.31", "tasmota1");
  reg.confirm("tasmota1", "", "cuarto", "enchufe", {{"POWER2", "tasmota1/bomba", "bomba"}});
  reg.add_manual(DriverKind::ESPHOME, "192.168.1.32", "esp1");
  reg.confirm("esp1", "", "cuarto", "enchufe", {{"switch/bomba", "esp1/bomba", "bomba"}});
  DeviceGateway gw(&reg);
  Command on;
  on.on = true;
  on.hw_max_s = 330;
  HttpRequest q;
  on.output = "enchufe1/bomba";
  CHECK(gw.build_command(on, q));
  CHECK(q.expected.hw_timer);
  on.output = "tasmota1/bomba";
  CHECK(gw.build_command(on, q));
  CHECK(q.expected.hw_timer);
  on.hw_max_s = 0;
  CHECK(gw.build_command(on, q));
  CHECK(!q.expected.hw_timer);
  on.hw_max_s = 330;
  on.output = "esp1/bomba";
  CHECK(gw.build_command(on, q));
  CHECK(!q.expected.hw_timer);
  // Tasmota arma el tope con PulseTime antes del ON: la primera petición consulta, no prende.
  Command tas;
  tas.output = "tasmota1/bomba";
  tas.on = true;
  tas.hw_max_s = 330;
  HttpRequest r;
  CHECK(gw.build_command(tas, r));
  CHECK_EQ(r.path, std::string("/cm?cmnd=PulseTime2"));
}

TEST_CASE("shelly toggle: riego de 5 min -> la válvula cubre confirmación y la bomba lo que resta + 30") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * M * 1000));
  sim.run_until(10 * H + 1);
  const Command *valve = last_on(sim.io, kValvula);
  CHECK(valve != nullptr);
  if (valve) CHECK_EQ(valve->hw_max_s, 450U);
  sim.run_until(10 * H + 5);
  const Command *pump = last_on(sim.io, kBomba);
  CHECK(pump != nullptr);
  // La bomba prende un tick después de confirmar la válvula: quedan ~299 s y 30 de margen.
  if (pump) CHECK(pump->hw_max_s >= 325U && pump->hw_max_s <= 330U);
}

TEST_CASE("shelly toggle: la reafirmación recalcula lo restante") {
  cptest::FakeIo io;
  cptest::FakeNotifier notifier;
  cptest::FakeLog log;
  Room r(&io, &notifier, &log);
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.pump.clear();  // sólo válvula: sale sola
  r.configure(cfg);
  uint32_t t = 10U * 3600U * 1000U;
  r.tick(cptest::at(10, 0), t);
  CHECK(r.irrigate_manual(1, 5 * 60 * 1000));
  r.tick(cptest::at(10, 0), t + 1000);
  const Command *first = last_on(io, kValvula);
  CHECK(first != nullptr);
  if (first) CHECK_EQ(first->hw_max_s, 450U);
  r.on_device_state(kValvula, true, cptest::at(10, 0), t + 2000);
  r.tick(cptest::at(10, 0), t + 3000);
  // Pasan 100 s y el equipo dice OFF: el master reafirma con lo que queda.
  r.on_device_state(kValvula, false, cptest::at(10, 1), t + 100000);
  size_t before = io.sent.size();
  for (uint32_t k = 101000; k <= 150000; k += 1000) r.tick(cptest::at(10, 2), t + k);
  const Command *again = last_on(io, kValvula);
  CHECK(io.sent.size() > before);
  CHECK(again != nullptr);
  if (again) {
    CHECK(again->cause.find("reafirma") != std::string::npos);
    CHECK(again->hw_max_s < 330U);
    CHECK(again->hw_max_s >= 30U + 100U);
  }
}

TEST_CASE("shelly toggle: confirmación a los 60 s deja 5 min de agua sin cortar válvula ni bomba") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(cptest::irrigation_room());
  constexpr uint32_t t0 = 1000000U;
  const auto tick = [&](uint32_t elapsed) { room.tick(cptest::at(10, elapsed / 60000U), t0 + elapsed); };
  tick(0);
  CHECK(room.irrigate_manual(1, 300000U));
  tick(1000);
  const Command *valve = last_on(io, kValvula);
  CHECK(valve != nullptr);
  const uint32_t valve_deadline = valve ? 1000U + valve->hw_max_s * 1000U : 0;
  if (valve) CHECK_EQ(valve->hw_max_s, 450U);
  // A mitad de la espera, también una reafirmación debe cubrir los 60 s pendientes.
  tick(61000);
  CHECK(last_on(io, kBomba) == nullptr);
  CHECK_EQ(room.irrigation().hardware_remaining_ms(t0 + 61000), 360000U);
  room.on_device_state(kValvula, true, cptest::at(10, 1), t0 + 61000);
  tick(61000);
  const Command *pump = last_on(io, kBomba);
  CHECK(pump != nullptr);
  const uint32_t pump_deadline = pump ? 61000U + pump->hw_max_s * 1000U : 0;
  if (pump) CHECK_EQ(pump->hw_max_s, 330U);
  for (uint32_t elapsed = 62000U; elapsed <= 361000U; elapsed += 1000U) {
    room.on_device_state(kValvula, true, cptest::at(10, elapsed / 60000U), t0 + elapsed);
    room.on_device_state(kBomba, true, cptest::at(10, elapsed / 60000U), t0 + elapsed);
    tick(elapsed);
  }
  CHECK(valve_deadline > 361000U);
  CHECK(pump_deadline > 361000U);
  const auto commands = io.to(kBomba);
  CHECK(!commands.empty() && !commands.back().on);
}

TEST_CASE("shelly toggle: una luz manual no lleva tope ni toggle_after") {
  Sim sim;
  RoomConfig cfg;
  cfg.roles = {{"luz", {"enchufe1/luz"}}};
  sim.room.configure(cfg);
  sim.start_at(2 * H);  // de noche: el ON que verificamos tiene que salir del manual
  sim.room.manual("enchufe1/luz", true, sim.ms(), 60000);
  sim.run_until(2 * H + 1);
  const Command *light = last_on(sim.io, "enchufe1/luz");
  CHECK(light != nullptr);
  if (!light) return;
  CHECK_EQ(light->cause, std::string("manual"));
  CHECK_EQ(light->hw_max_s, 0U);
  DeviceRegistry reg;
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  reg.confirm("enchufe1", "", "cuarto", "enchufe", {{"switch:0", "enchufe1/luz", "luz"}});
  DeviceGateway gw(&reg);
  HttpRequest request;
  CHECK(gw.build_command(*light, request));
  CHECK_EQ(request.path, std::string("/rpc/Switch.Set?id=0&on=true"));
}

TEST_CASE("shelly toggle: pulso de CO2 de 5 s -> 10 s") {
  Sim sim;
  sim.room.configure(co2_con_pulso(5000));
  sim.each_second = [](Sim &s) {
    if (s.s % 5 == 0) {
      s.room.on_sensor("gas/co2", 800.0f, s.ms(), s.wall());
      s.room.on_sensor("luz1/lux", 5000.0f, s.ms(), s.wall());
    }
  };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 30);
  const Command *c = last_on(sim.io, kCo2);
  CHECK(c != nullptr);
  if (c) CHECK_EQ(c->hw_max_s, 10U);
}

TEST_CASE("shelly toggle: manual con duración, manual sin duración y salidas de otro rol") {
  Sim sim;
  sim.room.configure(riego_con_extras());
  sim.each_second = leer_co2;
  sim.start_at(10 * H);
  // Válvula de zona a mano 60 s -> 60 + 30.
  sim.room.manual(kValvula, true, sim.ms(), 60000);
  // CO2 a mano 20 s -> 20 + 5.
  sim.room.manual(kCo2, true, sim.ms(), 20000);
  // Extractor (otro rol) a mano 60 s: sin tope.
  sim.room.manual("enchufe1/extractor", true, sim.ms(), 60000);
  // Bomba a mano sin duración: riego sin tope de zona -> 0.
  sim.room.manual(kBomba, true, sim.ms());
  sim.run_until(10 * H + 2);
  const Command *v = last_on(sim.io, kValvula);
  const Command *g = last_on(sim.io, kCo2);
  const Command *e = last_on(sim.io, "enchufe1/extractor");
  const Command *b = last_on(sim.io, kBomba);
  CHECK(v != nullptr && g != nullptr && e != nullptr && b != nullptr);
  if (v) CHECK(v->hw_max_s >= 88U && v->hw_max_s <= 90U);
  if (g) CHECK(g->hw_max_s >= 23U && g->hw_max_s <= 25U);
  if (e) CHECK_EQ(e->hw_max_s, 0U);
  if (b) CHECK_EQ(b->hw_max_s, 0U);
}

TEST_CASE("shelly toggle: CO2 a mano sin duración usa el pulso máximo (30 s)") {
  Sim sim;
  sim.room.configure(riego_con_extras());
  sim.each_second = leer_co2;
  sim.start_at(10 * H);
  sim.room.manual(kCo2, true, sim.ms());
  sim.run_until(10 * H + 2);
  const Command *g = last_on(sim.io, kCo2);
  CHECK(g != nullptr);
  if (g) CHECK_EQ(g->hw_max_s, 30U);
}
