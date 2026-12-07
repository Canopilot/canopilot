// El gas se decide con la lectura del sensor de CO2, siempre: aunque el ambiente de CO2 esté apagado o sin objetivo,
// y con las luces apagadas. Sin sensor, sin lectura vigente o desde el tope duro (2000 ppm), no abre ni en manual; sin
// sensor de CO2 en el cuarto no se arma la válvula ni un ambiente que suba el CO2.
#include <map>
#include <string>

#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;
using namespace cptest;

namespace {

const char *kValvula = "gas/valve";

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

ControllerConfig ambiente_co2(const std::vector<std::string> &puntos = {"gas"}) {
  ControllerConfig co2;
  co2.id = "co2";
  co2.variable = Variable::CO2;
  co2.source = {SourceOp::SINGLE, puntos};
  co2.targets = {{"vege", {1200, 1200}}};
  co2.band = 100;
  co2.outputs = {{"co2_valvula", Direction::RAISES}};
  co2.pulse_ms = 20000;
  co2.wait_ms = 120000;
  return co2;
}

RoomConfig sala(bool con_ambiente) {
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.roles = {{"co2_valvula", {kValvula}}};
  if (con_ambiente) c.controllers = {ambiente_co2()};
  return c;
}

// Un cuarto con la luz prendida y la lectura de CO2 que se pida cada 5 s (NAN = el sensor no manda nada).
struct Cuarto {
  Sim sim;
  float ppm;
  float lux{5000.0f};
  Cuarto(const RoomConfig &config, float ppm_) : ppm(ppm_) {
    sim.room.configure(config);
    sim.each_second = [this](Sim &s) {
      if (s.s % 5 != 0) return;
      s.room.on_sensor("luz1/lux", this->lux, s.ms(), s.wall());
      if (std::isfinite(this->ppm)) s.room.on_sensor("gas/co2", this->ppm, s.ms(), s.wall());
    };
    sim.start_at(10 * H);
    sim.run_until(10 * H + M);
  }
  // Pide la válvula a mano 60 s y dice si llegó a mandarse abierta.
  bool manual_abre() {
    sim.room.manual(kValvula, true, sim.ms(), 60000);
    sim.run_until(sim.s + 30);
    for (const auto &cmd : sim.io.to(kValvula))
      if (cmd.on) return true;
    return false;
  }
};

}  // namespace

TEST_CASE("CO2: con 2500 ppm y el ambiente apagado o sin objetivo, el manual no abre") {
  RoomConfig apagado = sala(true);
  apagado.controllers[0].enabled = false;
  RoomConfig sin_objetivo = sala(true);
  sin_objetivo.controllers[0].targets.clear();
  for (const RoomConfig &config : {apagado, sin_objetivo, sala(false)}) {
    Cuarto c(config, 2500.0f);
    CHECK(!c.manual_abre());
    // El guardián lee el sensor aunque el ambiente no lo haga.
    CHECK(c.sim.room.co2_guard().has(Co2Block::HIGH));
    CHECK(c.sim.room.co2_reading_block(c.sim.ms()).find("tope de 2000 ppm") != std::string::npos);
  }
  // Control: el mismo cuarto con 800 ppm sí abre a mano.
  RoomConfig control = sala(true);
  control.controllers[0].enabled = false;
  Cuarto ok(control, 800.0f);
  CHECK(ok.manual_abre());
}

TEST_CASE("CO2: sin lectura, o sin sensor de CO2, el manual no abre y dice por qué") {
  Cuarto sin_lectura(sala(true), NAN);
  CHECK(!sin_lectura.manual_abre());
  CHECK_EQ(sin_lectura.sim.room.co2_reading_block(sin_lectura.sim.ms()), std::string("sin lectura de CO2"));
  Cuarto sin_sensor(sala(false), NAN);
  CHECK(!sin_sensor.manual_abre());
  CHECK_EQ(sin_sensor.sim.room.co2_reading_block(sin_sensor.sim.ms()), std::string("sin sensor de CO2"));
  // El sensor se cae con la válvula ya armada: la lectura vence y el manual deja de abrir.
  Cuarto cae(sala(false), 800.0f);
  CHECK(cae.manual_abre());
  cae.sim.room.manual(kValvula, false, cae.sim.ms(), 0);
  cae.ppm = NAN;
  cae.sim.run_until(cae.sim.s + 15 * M);
  const size_t antes = cae.sim.io.to(kValvula).size();
  cae.sim.room.manual(kValvula, true, cae.sim.ms(), 60000);
  cae.sim.run_until(cae.sim.s + 30);
  const auto ordenes = cae.sim.io.to(kValvula);
  bool abrio = false;
  for (size_t i = antes; i < ordenes.size(); i++) abrio = abrio || ordenes[i].on;
  CHECK(!abrio);
  CHECK_EQ(cae.sim.room.co2_reading_block(cae.sim.ms()), std::string("sin lectura de CO2"));
}

TEST_CASE("CO2: el guardián lee el sensor con las luces apagadas") {
  Cuarto c(sala(true), 2500.0f);
  c.lux = 0.0f;
  c.sim.run_until(c.sim.s + 2 * M);
  CHECK(c.sim.room.controller_steps()[0].why == ControllerWhy::CO2_LIGHTS_OFF);
  CHECK(c.sim.room.co2_guard().has(Co2Block::HIGH));
}

TEST_CASE("perder la señal de CO2 con la válvula asignada corta la dosificación automática") {
  Cuarto c(sala(true), 800.0f);
  CHECK(c.sim.when(kValvula, true) >= 0);
  c.ppm = NAN;
  c.sim.room.forget_signal("gas/co2");
  const size_t antes = c.sim.io.to(kValvula).size();
  c.sim.run_until(c.sim.s + 6 * M);
  const auto ordenes = c.sim.io.to(kValvula);
  for (size_t i = antes; i < ordenes.size(); ++i) CHECK(!ordenes[i].on);
  CHECK_EQ(c.sim.room.co2_reading_block(c.sim.ms()), std::string("sin lectura de CO2"));
}

TEST_CASE("CO2: el tope de Ajustes se puede bajar, nunca subir de 2000 ppm") {
  Cuarto c(sala(true), 1900.0f);
  c.sim.room.set_co2_max_ppm(5000.0f);
  CHECK_EQ(c.sim.room.co2_guard().config().max_ppm, 2000.0f);
  c.sim.room.set_co2_max_ppm(1800.0f);
  c.sim.run_until(c.sim.s + M);
  CHECK(c.sim.room.co2_guard().has(Co2Block::HIGH));
  CHECK(!c.manual_abre());
}

TEST_CASE("CO2: el guardián olvida al sensor que dejó de ser fuente y suelta el congelado") {
  RoomConfig config = sala(false);
  config.controllers = {ambiente_co2({"old"})};
  Sim sim;
  sim.room.configure(config);
  sim.each_second = [](Sim &s) {
    if (s.s % 5 != 0) return;
    s.room.on_sensor("luz1/lux", 5000.0f, s.ms(), s.wall());
    s.room.on_sensor("old/co2", 900.0f, s.ms(), s.wall());  // trabado: siempre el mismo número
    s.room.on_sensor("new/co2", static_cast<float>(1000 + (s.s / 5) % 7), s.ms(), s.wall());
  };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 7 * M);
  CHECK(sim.room.co2_guard().has(Co2Block::FROZEN));
  config.controllers = {ambiente_co2({"new"})};
  sim.room.configure(config);
  sim.run_until(sim.s + 5 * M);
  CHECK(!sim.room.co2_guard().has(Co2Block::FROZEN));
}

TEST_CASE("CO2: sin sensor de CO2 no se asigna la válvula ni se arma un ambiente que suba; la que ya estaba queda") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const auto confirm = [&m](const std::string &body) {
    return m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), 1000);
  };
  const std::string potencia = R"({"id":"potencia","room":"cuarto","kind":"potencia","links":[)"
                               R"({"entity":"switch/Valvula CO2","key":"potencia/valvula","role":"co2_valvula"},)"
                               R"({"entity":"switch/Extractor","key":"potencia/extractor","role":"extractor"}]})";
  const std::string ambiente = R"({"controllers":[{"id":"gas","variable":"co2","source":{"op":"single","points":["clima"]},)"
                               R"("targets":[{"phase":"vege","day":1000,"night":1000}],"band":50,)"
                               R"("outputs":[{"role":"co2_valvula","direction":"raises"}],"pulse_s":5,"wait_s":5}]})";
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.31", "potencia", false, 0);
  // El equipo publica el tope de CO2: sin ese ajuste la válvula co2_valvula no se confirma.
  m.on_esphome_event("potencia", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, at(10, 0), 1000);
  const ApiResponse sin = confirm(potencia);
  CHECK_EQ(sin.status, 400);
  CHECK(sin.body.find("sensor de CO2") != std::string::npos);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", ambiente, at(10, 0), 1000).status, 400);
  // Con un Clima que mide CO2, las dos cosas se arman.
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "clima", false, 0);
  CHECK_EQ(confirm(R"({"id":"clima","room":"cuarto","kind":"clima","links":[{"entity":"sensor/CO2","key":"clima/co2"}]})").status, 200);
  CHECK_EQ(confirm(potencia).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", ambiente, at(10, 0), 1000).status, 200);
  // La válvula ya armada sigue armada. La fuente que el ambiente ya usaba también, aunque el
  // sensor haya dejado de publicar. Un ambiente nuevo sigue sin poder armarse.
  CHECK_EQ(confirm(R"({"id":"clima","room":"cuarto","kind":"clima","links":[]})").status, 200);
  CHECK_EQ(confirm(potencia).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", ambiente, at(10, 0), 1000).status, 200);
  const std::string otra = R"({"controllers":[{"id":"gas2","variable":"co2","source":{"op":"single","points":["clima"]},)"
                           R"("targets":[{"phase":"vege","day":1000,"night":1000}],"band":50,)"
                           R"("outputs":[{"role":"co2_valvula","direction":"raises"}],"pulse_s":5,"wait_s":5}]})";
  const auto before = m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 1000).body;
  const auto saved = store.data;
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", otra, at(10, 0), 1000).status, 400);
  CHECK_EQ(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 1000).body, before);
  CHECK(store.data == saved);
}
