#include <cmath>

#include "controller.h"
#include "harness.h"
#include "vpd.h"

using namespace cp;

namespace {

struct Bench {
  SignalTable signals;
  PhaseTable phases;
  LightState light{LightState::ON};
  bool exhaust{false};
  uint32_t now{0};

  ControllerContext ctx() {
    ControllerContext c;
    c.signals = &this->signals;
    c.now_ms = this->now;
    c.phase = &this->phases.active();
    c.light = this->light;
    c.exhaust_on = this->exhaust;
    return c;
  }
  // Publica la lectura y corre un paso un segundo después.
  ControllerStep feed(Controller &ctrl, const char *key, float value) {
    this->now += 1000;
    this->signals.set(key, value, this->now);
    return ctrl.step(this->ctx());
  }
};

bool demand(const ControllerStep &step, const char *role) {
  for (const auto &d : step.demands) {
    if (d.role == role)
      return d.on;
  }
  return false;
}

ControllerConfig hygrostat() {
  ControllerConfig c;
  c.id = "hr";
  c.variable = Variable::RH;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {50.0f, 50.0f}}};
  c.band = 5.0f;
  c.outputs = {{"deshumidificador", Direction::LOWERS}};
  return c;
}

ControllerConfig co2_controller() {
  ControllerConfig c;
  c.id = "co2";
  c.variable = Variable::CO2;
  c.source = {SourceOp::SINGLE, {"co2a"}};
  c.targets = {{"vege", {1200.0f, NAN}}};
  c.band = 100.0f;
  c.outputs = {{"co2_valvula", Direction::RAISES}};
  c.pulse_ms = 5000;
  c.wait_ms = 60000;
  return c;
}

}  // namespace

TEST_CASE("banda total centrada: RAISES cruza de 0.95 a 1.05 sin apagar en 1.0") {
  Bench b;
  ControllerConfig c;
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {1.0f, 1.0f}}};
  c.band = 0.1f;
  c.outputs = {{"calefactor", Direction::RAISES}};
  Controller ctrl(c);
  CHECK(!demand(b.feed(ctrl, "clima1/temp", 0.96f), "calefactor"));
  CHECK(demand(b.feed(ctrl, "clima1/temp", 0.95f), "calefactor"));
  CHECK(demand(b.feed(ctrl, "clima1/temp", 1.0f), "calefactor"));
  CHECK(demand(b.feed(ctrl, "clima1/temp", 1.04f), "calefactor"));
  CHECK(!demand(b.feed(ctrl, "clima1/temp", 1.05f), "calefactor"));
  CHECK(!demand(b.feed(ctrl, "clima1/temp", 1.0f), "calefactor"));
  CHECK(!demand(b.feed(ctrl, "clima1/temp", 0.96f), "calefactor"));
  CHECK(demand(b.feed(ctrl, "clima1/temp", 0.95f), "calefactor"));
}

TEST_CASE("higrostato: respeta la banda") {
  Bench b;
  Controller ctrl(hygrostat());
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 52.0f), "deshumidificador"));  // adentro de la banda
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 52.4f), "deshumidificador"));
  CHECK(demand(b.feed(ctrl, "clima1/rh", 52.5f), "deshumidificador"));   // objetivo + media banda: arranca
  CHECK(demand(b.feed(ctrl, "clima1/rh", 50.0f), "deshumidificador"));   // cruza el objetivo sin parar
  CHECK(demand(b.feed(ctrl, "clima1/rh", 47.6f), "deshumidificador"));
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 47.5f), "deshumidificador"));  // objetivo - media banda: para
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 52.4f), "deshumidificador"));  // no rearranca dentro de la banda
  const ControllerStep s = b.feed(ctrl, "clima1/rh", 56.0f);
  CHECK(demand(s, "deshumidificador"));
  CHECK(s.active);
  CHECK(s.why == ControllerWhy::DEMAND);
  CHECK_NEAR(s.target, 50.0, 1e-6);
}

TEST_CASE("banda total centrada: LOWERS cruza de 1.05 a 0.95 sin apagar en 1.0") {
  Bench b;
  ControllerConfig c = hygrostat();
  c.targets = {{"vege", {1.0f, 1.0f}}};
  c.band = 0.1f;
  Controller ctrl(c);
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 1.04f), "deshumidificador"));
  CHECK(demand(b.feed(ctrl, "clima1/rh", 1.05f), "deshumidificador"));
  CHECK(demand(b.feed(ctrl, "clima1/rh", 1.0f), "deshumidificador"));
  CHECK(demand(b.feed(ctrl, "clima1/rh", 0.96f), "deshumidificador"));
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 0.95f), "deshumidificador"));
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 1.0f), "deshumidificador"));
  CHECK(!demand(b.feed(ctrl, "clima1/rh", 1.04f), "deshumidificador"));
  CHECK(demand(b.feed(ctrl, "clima1/rh", 1.05f), "deshumidificador"));
}

TEST_CASE("banda total centrada: ambos bordes decimales cuentan dentro y el exterior queda fuera") {
  Bench b;
  ControllerConfig c = hygrostat();
  c.targets = {{"vege", {1.0f, 1.0f}}};
  c.band = 0.1f;
  c.outputs.clear();
  Controller ctrl(c);
  for (float value : {0.95f, 1.0f, 1.05f}) {
    b.now += 60000;
    b.signals.set("clima1/rh", value, b.now);
    ControllerContext ctx = b.ctx();
    ctx.wall_day = 0;
    ctx.sec_of_day = static_cast<int32_t>(b.now / 1000);
    CHECK(ctrl.step(ctx).why == ControllerWhy::IN_BAND);
  }
  CHECK_EQ(ctrl.today().day.in, 3u);
  CHECK_EQ(ctrl.today().day.total, 3u);
  CHECK(b.feed(ctrl, "clima1/rh", 0.949f).why == ControllerWhy::OUT_OF_BAND);
  CHECK(b.feed(ctrl, "clima1/rh", 1.051f).why == ControllerWhy::OUT_OF_BAND);
}

TEST_CASE("controlador: día y noche cambian el objetivo") {
  Bench b;
  ControllerConfig c = hygrostat();
  c.targets = {{"vege", {60.0f, 45.0f}}};
  Controller ctrl(c);
  b.light = LightState::ON;
  ControllerStep s = b.feed(ctrl, "clima1/rh", 52.0f);
  CHECK_NEAR(s.target, 60.0, 1e-6);
  CHECK(!demand(s, "deshumidificador"));
  b.light = LightState::OFF;
  s = b.feed(ctrl, "clima1/rh", 52.0f);
  CHECK_NEAR(s.target, 45.0, 1e-6);
  CHECK(demand(s, "deshumidificador"));  // 52 >= 45 + 5/2
  b.light = LightState::UNKNOWN;  // arranque sin hora: rige la noche
  s = b.feed(ctrl, "clima1/rh", 52.0f);
  CHECK_NEAR(s.target, 45.0, 1e-6);
}

TEST_CASE("controlador: T toma el objetivo de fase; VPD sin banda no actúa") {
  Bench b;  // fase activa vege: día 25 °C / 65 %, noche 21 °C / 65 %
  ControllerConfig t;
  t.variable = Variable::TEMP;
  t.source = {SourceOp::SINGLE, {"clima1"}};
  t.band = 1.0f;
  t.outputs = {{"aire", Direction::LOWERS}};
  Controller thermo(t);
  b.light = LightState::OFF;
  ControllerStep s = b.feed(thermo, "clima1/temp", 22.5f);
  CHECK_NEAR(s.target, 21.0, 1e-6);
  CHECK(demand(s, "aire"));

  CHECK(b.phases.activate("flora"));  // noche de flora: 20 °C
  s = b.feed(thermo, "clima1/temp", 22.5f);
  CHECK_NEAR(s.target, 20.0, 1e-6);

  ControllerConfig v;
  v.variable = Variable::VPD;
  v.source = {SourceOp::SINGLE, {"clima1"}};
  v.outputs = {{"deshumidificador", Direction::RAISES}};
  v.targets = {{"flora", {NAN, NAN}}};  // hereda la fase; banda 0 sigue bloqueando el control
  Controller vpd(v);
  b.signals.set("clima1/rh", 60.0f, b.now);
  s = b.feed(vpd, "clima1/temp", 25.0f);
  CHECK(!s.active);
  CHECK(s.why == ControllerWhy::BAD_BAND);
  CHECK(!demand(s, "deshumidificador"));
}

TEST_CASE("controlador VPD: el deshumidificador sube el VPD y arranca con VPD bajo") {
  Bench b;
  ControllerConfig v;
  v.variable = Variable::VPD;
  v.source = {SourceOp::AVERAGE, {"clima1", "clima2"}};
  v.targets = {{"vege", {1.0f, 0.8f}}};
  v.band = 0.1f;
  v.outputs = {{"deshumidificador", Direction::RAISES}};
  Controller ctrl(v);
  b.signals.set("clima1/temp", 25.0f, b.now);
  b.signals.set("clima2/temp", 25.0f, b.now);
  b.signals.set("clima2/rh", 75.0f, b.now);
  const ControllerStep s = b.feed(ctrl, "clima1/rh", 75.0f);  // VPD ≈ 0,79 kPa
  CHECK_NEAR(s.value, vpd_air_kpa(25.0f, 75.0f), 1e-5);
  CHECK(demand(s, "deshumidificador"));
}

TEST_CASE("termostato: aire y calefactor nunca prenden juntos") {
  Bench b;
  ControllerConfig c;
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {25.0f, 25.0f}}};
  c.band = 1.0f;
  c.outputs = {{"aire", Direction::LOWERS}, {"calefactor", Direction::RAISES}};
  Controller ctrl(c);
  const float ramp[] = {27, 26, 25.5f, 25, 24.5f, 24, 23, 24, 24.9f, 25, 26, 25.2f, 25};
  for (float t : ramp) {
    const ControllerStep s = b.feed(ctrl, "clima1/temp", t);
    CHECK(!(demand(s, "aire") && demand(s, "calefactor")));
  }
}

TEST_CASE("controlador: fuente vencida apaga salidas y avisa") {
  Bench b;
  Controller ctrl(hygrostat());
  CHECK(demand(b.feed(ctrl, "clima1/rh", 70.0f), "deshumidificador"));
  b.now += 181000;  // 181 s sin dato
  CHECK(ctrl.step(b.ctx()).demands.empty());
  b.now += kDefaultControllerNoDataGraceMs;
  const ControllerStep s = ctrl.step(b.ctx());
  CHECK(s.no_data);
  CHECK(!s.active);
  CHECK(s.why == ControllerWhy::NO_DATA);
  CHECK(!demand(s, "deshumidificador"));
  CHECK_EQ(s.demands.size(), 1U);  // la orden de apagar sale igual
}

TEST_CASE("co2: tildado co2_night inyecta de noche; sin objetivo de noche sigue el de día") {
  Bench b;
  ControllerConfig c = co2_controller();  // objetivo 1200 de día, noche vacía
  c.co2_night = true;
  Controller ctrl(c);
  b.light = LightState::OFF;
  ControllerStep s = b.feed(ctrl, "co2a/co2", 600.0f);
  CHECK(demand(s, "co2_valvula"));
  CHECK(s.why != ControllerWhy::CO2_LIGHTS_OFF);
  CHECK_NEAR(s.target, 1200.0f, 1e-3);

  // Con objetivo de noche propio, rige ése: 500 ppm ya está arriba de 400 + 50 → no pide.
  ControllerConfig c2 = co2_controller();
  c2.co2_night = true;
  c2.targets = {{"vege", {1200.0f, 400.0f}}};
  Controller ctrl2(c2);
  s = b.feed(ctrl2, "co2a/co2", 500.0f);
  CHECK(!demand(s, "co2_valvula"));
  CHECK_NEAR(s.target, 400.0f, 1e-3);

  // El extractor bloquea igual de noche.
  Controller ctrl3(c);
  b.exhaust = true;
  s = b.feed(ctrl3, "co2a/co2", 600.0f);
  CHECK(!demand(s, "co2_valvula"));
  CHECK(s.why == ControllerWhy::CO2_EXHAUST);
}

TEST_CASE("co2: no inyecta con luces apagadas ni con el extractor prendido") {
  Bench b;
  Controller ctrl(co2_controller());
  b.light = LightState::OFF;
  ControllerStep s = b.feed(ctrl, "co2a/co2", 600.0f);
  CHECK(!demand(s, "co2_valvula"));
  CHECK(s.why == ControllerWhy::CO2_LIGHTS_OFF);

  b.light = LightState::UNKNOWN;  // arranque sin hora: no se sabe si hay luz, no inyecta
  s = b.feed(ctrl, "co2a/co2", 600.0f);
  CHECK(!demand(s, "co2_valvula"));
  CHECK(s.why == ControllerWhy::CO2_LIGHTS_OFF);

  b.light = LightState::ON;
  b.exhaust = true;
  s = b.feed(ctrl, "co2a/co2", 600.0f);
  CHECK(!demand(s, "co2_valvula"));
  CHECK(s.why == ControllerWhy::CO2_EXHAUST);

  b.exhaust = false;
  s = b.feed(ctrl, "co2a/co2", 600.0f);
  CHECK(demand(s, "co2_valvula"));
  b.exhaust = true;  // prende el extractor en medio del pulso: corta
  s = b.feed(ctrl, "co2a/co2", 600.0f);
  CHECK(!demand(s, "co2_valvula"));
}

TEST_CASE("co2 proporcional: el pulso va del mínimo cerca del objetivo al máximo en el aire de afuera") {
  ControllerConfig c = co2_controller();  // objetivo 1200, pulso 5 s
  CHECK_EQ(co2_pulse_ms(c, 400.0f, 1200.0f), 5000u);  // sin máximo: pulso fijo
  c.pulse_max_ms = 30000;
  CHECK_EQ(co2_pulse_ms(c, 400.0f, 1200.0f), 30000u);   // aire de afuera: máximo
  CHECK_EQ(co2_pulse_ms(c, 200.0f, 1200.0f), 30000u);   // sensor por debajo del aire: no pasa del máximo
  CHECK_EQ(co2_pulse_ms(c, 800.0f, 1200.0f), 17500u);   // a mitad de camino: mitad
  CHECK_EQ(co2_pulse_ms(c, 1100.0f, 1200.0f), 8125u);   // cerca: poco más que el mínimo
  CHECK_EQ(co2_pulse_ms(c, 1300.0f, 1200.0f), 5000u);   // pasado del objetivo: mínimo
  CHECK_EQ(co2_pulse_ms(c, NAN, 1200.0f), 5000u);
  CHECK_EQ(co2_pulse_ms(c, 300.0f, 350.0f), 30000u);    // objetivo bajo el aire de afuera: máximo
  c.pulse_max_ms = 3000;  // máximo menor que el pulso: fijo
  CHECK_EQ(co2_pulse_ms(c, 400.0f, 1200.0f), 5000u);
}

TEST_CASE("co2 proporcional: lejos abre más que cerca, y cada pulso se mide al abrir") {
  Bench b;
  ControllerConfig c = co2_controller();  // pulso 5 s, espera 60 s, objetivo 1200, banda 100
  c.pulse_max_ms = 30000;
  Controller ctrl(c);
  CHECK(demand(b.feed(ctrl, "co2a/co2", 400.0f), "co2_valvula"));  // abre con 400: pulso de 30 s
  int open_s = 1;
  for (int i = 0; i < 40; i++)
    open_s += demand(b.feed(ctrl, "co2a/co2", 1000.0f), "co2_valvula");  // subir durante el pulso no lo acorta
  CHECK_EQ(open_s, 30);
  b.now += 60000;
  CHECK(demand(b.feed(ctrl, "co2a/co2", 1072.0f), "co2_valvula"));  // segundo pulso, cerca: 9 s
  open_s = 1;
  for (int i = 0; i < 20; i++)
    open_s += demand(b.feed(ctrl, "co2a/co2", 1072.0f), "co2_valvula");
  CHECK_EQ(open_s, 9);
}

TEST_CASE("co2: pulsa, espera la mezcla y para al llegar al objetivo") {
  Bench b;
  Controller ctrl(co2_controller());  // pulso 5 s, espera 60 s, objetivo 1200, banda 100
  CHECK(!demand(b.feed(ctrl, "co2a/co2", 1151.0f), "co2_valvula"));  // dentro: aún no inicia el ciclo
  CHECK(demand(b.feed(ctrl, "co2a/co2", 1150.0f), "co2_valvula"));   // borde inferior incluido: arranca el pulso
  int open_s = 1;
  for (int i = 0; i < 10; i++)
    open_s += demand(b.feed(ctrl, "co2a/co2", 1000.0f), "co2_valvula");
  CHECK_EQ(open_s, 5);  // 5 s abierta y cerrada durante la espera
  ControllerStep s = b.feed(ctrl, "co2a/co2", 1100.0f);
  CHECK(s.why == ControllerWhy::CO2_WAIT);
  b.now += 60000;
  s = b.feed(ctrl, "co2a/co2", 1150.0f);  // terminó la espera y sigue bajo el objetivo: otro pulso
  CHECK(demand(s, "co2_valvula"));
  b.now += 5000;
  CHECK(!demand(b.feed(ctrl, "co2a/co2", 1150.0f), "co2_valvula"));
  b.now += 60000;
  s = b.feed(ctrl, "co2a/co2", 1210.0f);  // llegó
  CHECK(!demand(s, "co2_valvula"));
  CHECK(s.why == ControllerWhy::IN_BAND);
}

namespace {

ControllerConfig phase_controller(Variable variable, Direction direction) {
  ControllerConfig c;
  c.id = "c";
  c.variable = variable;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.band = variable == Variable::VPD ? 0.1f : 5.0f;
  c.outputs = {{"deshumidificador", direction}};
  return c;
}

}  // namespace

TEST_CASE("fase por VPD: el controlador de VPD toma el de la fase; el de HR queda inactivo con su causa") {
  Bench b;  // vege por VPD: 1,1 kPa de día, 0,9 de noche
  Controller by_vpd(phase_controller(Variable::VPD, Direction::RAISES));
  b.signals.set("clima1/rh", 80.0f, b.now);  // 25 °C y 80 % = 0,63 kPa: húmedo para lo que pide la fase
  ControllerStep s = b.feed(by_vpd, "clima1/temp", 25.0f);
  CHECK(s.active);
  CHECK_NEAR(s.target, 1.1, 1e-6);
  CHECK(demand(s, "deshumidificador"));

  b.light = LightState::OFF;
  s = b.feed(by_vpd, "clima1/temp", 25.0f);
  CHECK_NEAR(s.target, 0.9, 1e-6);

  Controller by_rh(phase_controller(Variable::RH, Direction::LOWERS));
  s = b.feed(by_rh, "clima1/rh", 80.0f);
  CHECK(!s.active);
  CHECK(s.why == ControllerWhy::PHASE_BY_VPD);
  CHECK(std::string(to_string(s.why)) == "phase_by_vpd");
  CHECK(!demand(s, "deshumidificador"));
  CHECK_EQ(s.demands.size(), 1U);  // la orden de apagar sale igual
}

TEST_CASE("fase por HR: el controlador de HR toma el de la fase; el de VPD queda inactivo con su causa") {
  Bench b;
  CHECK(b.phases.activate("secado"));  // por HR: 60 %
  Controller by_rh(phase_controller(Variable::RH, Direction::LOWERS));
  ControllerStep s = b.feed(by_rh, "clima1/rh", 70.0f);
  CHECK(s.active);
  CHECK_NEAR(s.target, 60.0, 1e-6);
  CHECK(demand(s, "deshumidificador"));

  Controller by_vpd(phase_controller(Variable::VPD, Direction::RAISES));
  b.signals.set("clima1/temp", 18.0f, b.now);
  s = b.feed(by_vpd, "clima1/rh", 70.0f);
  CHECK(!s.active);
  CHECK(s.why == ControllerWhy::PHASE_BY_RH);
  CHECK(std::string(to_string(s.why)) == "phase_by_rh");
  CHECK(!demand(s, "deshumidificador"));
}

TEST_CASE("fase por VPD o HR: un objetivo explícito del controlador gana, y la franja decide el modo") {
  Bench b;
  ControllerConfig c = phase_controller(Variable::RH, Direction::LOWERS);
  c.targets = {{"vege", {50.0f, 50.0f}}};
  Controller explicit_rh(c);
  const ControllerStep s = b.feed(explicit_rh, "clima1/rh", 70.0f);
  CHECK(s.active);
  CHECK_NEAR(s.target, 50.0, 1e-6);

  // Una fase con el día por VPD y la noche por HR: cada franja habla con el controlador de su modo.
  Phase mixed = *b.phases.find("flora");
  mixed.name = "mixta";
  mixed.night = setpoint_by_rh(20.0f, 55.0f);
  CHECK(b.phases.upsert(mixed));
  CHECK(b.phases.activate("mixta"));
  Controller by_rh(phase_controller(Variable::RH, Direction::LOWERS));
  Controller by_vpd(phase_controller(Variable::VPD, Direction::RAISES));
  b.light = LightState::ON;
  CHECK(b.feed(by_rh, "clima1/rh", 70.0f).why == ControllerWhy::PHASE_BY_VPD);
  CHECK(b.feed(by_vpd, "clima1/temp", 25.0f).why != ControllerWhy::PHASE_BY_RH);
  b.light = LightState::OFF;
  CHECK_NEAR(b.feed(by_rh, "clima1/rh", 70.0f).target, 55.0, 1e-6);
  CHECK(b.feed(by_vpd, "clima1/temp", 25.0f).why == ControllerWhy::PHASE_BY_RH);
}

// ---- Controladores opuestos que se pisan -------------------------------------------------

namespace {

// Controlador de temperatura con objetivo fijo (día y noche) en la fase vege y una sola salida.
ControllerConfig termo(const char *id, const char *role, Direction direction, float target, float band) {
  ControllerConfig c;
  c.id = id;
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {target, target}}};
  c.band = band;
  c.outputs = {{role, direction}};
  return c;
}

std::vector<Phase> fases_vege() {
  Phase vege;
  vege.name = "vege";
  return {vege};
}

// Sube la T de 10 a 35 °C y la vuelve a bajar, como pasa en el cuarto: la histéresis depende del camino.
// true si en algún paso los dos quedan prendidos a la vez, con la luz dada (de día o de noche).
bool se_pisan_barriendo(const ControllerConfig &a, const ControllerConfig &b, LightState light) {
  Controller ca(a);
  Controller cb(b);
  Bench bench;
  bench.light = light;
  std::vector<float> barrido;
  // Bandas desde 0.5: sus nuevos bordes caen cada 0.25; un paso de 0.5 omitiría solapamientos.
  for (int i = 0; i <= 100; i++) barrido.push_back(10.0f + 0.25f * static_cast<float>(i));
  for (int i = 100; i >= 0; i--) barrido.push_back(10.0f + 0.25f * static_cast<float>(i));
  bool juntos = false;
  for (float t : barrido) {
    bench.now += 1000;
    bench.signals.set("clima1/temp", t, bench.now);
    const ControllerStep sa = ca.step(bench.ctx());
    const ControllerStep sb = cb.step(bench.ctx());
    juntos = juntos || (demand(sa, a.outputs[0].role.c_str()) && demand(sb, b.outputs[0].role.c_str()));
  }
  return juntos;
}

}  // namespace

TEST_CASE("controladores opuestos: calefactor 22 banda 1 y aire 20 banda 1 se pisan y el aviso dice la fase") {
  const ControllerConfig calef = termo("calef", "calefactor", Direction::RAISES, 22.0f, 1.0f);
  const ControllerConfig aire = termo("aire", "aire", Direction::LOWERS, 20.0f, 1.0f);
  CHECK(se_pisan_barriendo(calef, aire, LightState::ON));
  const std::string aviso = controllers_clash({calef, aire}, fases_vege());
  CHECK(aviso.find("se pisan") != std::string::npos);
  CHECK(aviso.find("vege") != std::string::npos);
  CHECK(!controllers_clash({aire, calef}, fases_vege()).empty());
}

TEST_CASE("controladores opuestos: mismo objetivo y banda no se pisan (en el borde nunca prenden juntos)") {
  const ControllerConfig calef = termo("calef", "calefactor", Direction::RAISES, 22.0f, 1.0f);
  // Antes 21 no chocaba con 22; ahora los dos cruzan la banda y comparten encendido. Bordes iguales sí son seguros.
  const ControllerConfig aire = termo("aire", "aire", Direction::LOWERS, 22.0f, 1.0f);
  CHECK(!se_pisan_barriendo(calef, aire, LightState::ON));
  CHECK(controllers_clash({calef, aire}, fases_vege()).empty());
  CHECK(controllers_clash({aire, calef}, fases_vege()).empty());
}

TEST_CASE("controladores opuestos: el barrido de T y controllers_clash coinciden en toda la grilla, de día y de noche") {
  const float objetivos_calef[] = {20.0f, 21.0f, 22.0f, 23.0f};
  const float objetivos_aire[] = {18.0f, 19.0f, 20.0f, 21.0f, 22.0f, 23.0f};
  const float bandas[] = {0.5f, 1.0f, 2.0f};
  int casos = 0;
  int distintos = 0;
  for (float tc : objetivos_calef)
    for (float ta : objetivos_aire)
      for (float bc : bandas)
        for (float ba : bandas) {
          const ControllerConfig calef = termo("calef", "calefactor", Direction::RAISES, tc, bc);
          const ControllerConfig aire = termo("aire", "aire", Direction::LOWERS, ta, ba);
          const bool regla = !controllers_clash({calef, aire}, fases_vege()).empty();
          for (LightState light : {LightState::ON, LightState::OFF}) {
            const bool barrido = se_pisan_barriendo(calef, aire, light);
            casos++;
            if (barrido != regla) {
              if (distintos == 0)
                std::printf("      primer caso distinto: calef %g banda %g, aire %g banda %g, barrido %d, regla %d\n",
                            static_cast<double>(tc), static_cast<double>(bc), static_cast<double>(ta),
                            static_cast<double>(ba), barrido ? 1 : 0, regla ? 1 : 0);
              distintos++;
            }
          }
        }
  CHECK_EQ(casos, 432);
  CHECK_EQ(distintos, 0);
}

TEST_CASE("controladores opuestos: de noche se pisan y de día no; el aviso dice noche") {
  ControllerConfig calef = termo("calef", "calefactor", Direction::RAISES, 22.0f, 1.0f);
  ControllerConfig aire = termo("aire", "aire", Direction::LOWERS, 20.0f, 1.0f);
  aire.targets = {{"vege", {26.0f, 20.0f}}};  // de día 26 (separado de 22); de noche 20 (se pisa con 22)
  CHECK(!se_pisan_barriendo(calef, aire, LightState::ON));
  CHECK(se_pisan_barriendo(calef, aire, LightState::OFF));
  const std::string aviso = controllers_clash({calef, aire}, fases_vege());
  CHECK(aviso.find("noche") != std::string::npos);
  CHECK(aviso.find("día") == std::string::npos);
}

TEST_CASE("controladores opuestos: se revisa cada fase; el aviso nombra la que se pisa") {
  ControllerConfig calef = termo("calef", "calefactor", Direction::RAISES, 22.0f, 1.0f);
  calef.targets = {{"vege", {22.0f, 22.0f}}, {"flora", {22.0f, 22.0f}}};
  ControllerConfig aire = termo("aire", "aire", Direction::LOWERS, 20.0f, 1.0f);
  aire.targets = {{"vege", {26.0f, 26.0f}}, {"flora", {20.0f, 20.0f}}};  // vege separada, flora se pisa
  Phase vege;
  vege.name = "vege";
  Phase flora;
  flora.name = "flora";
  const std::string aviso = controllers_clash({calef, aire}, {vege, flora});
  CHECK(aviso.find("flora") != std::string::npos);
  CHECK(aviso.find("vege") == std::string::npos);
}

TEST_CASE("controladores opuestos: la fuente no cuenta, la variable sí, y un deshabilitado no entra") {
  const ControllerConfig calef = termo("calef", "calefactor", Direction::RAISES, 22.0f, 1.0f);
  ControllerConfig aire = termo("aire", "aire", Direction::LOWERS, 20.0f, 1.0f);
  aire.source = {SourceOp::AVERAGE, {"clima2", "clima3"}};  // otra fuente, misma variable: se pisan igual
  CHECK(!controllers_clash({calef, aire}, fases_vege()).empty());
  aire.variable = Variable::RH;  // otra variable: no se pisan
  CHECK(controllers_clash({calef, aire}, fases_vege()).empty());
  aire.variable = Variable::TEMP;
  aire.enabled = false;  // deshabilitado: nunca prende
  CHECK(controllers_clash({calef, aire}, fases_vege()).empty());
}

TEST_CASE("controladores: dos del mismo sentido no se pisan, y los opuestos bien separados tampoco") {
  CHECK(controllers_clash({termo("c1", "calefactor", Direction::RAISES, 22.0f, 1.0f),
                           termo("c2", "calefactor2", Direction::RAISES, 20.0f, 1.0f)},
                          fases_vege())
            .empty());
  CHECK(controllers_clash({termo("calef", "calefactor", Direction::RAISES, 22.0f, 1.0f),
                           termo("aire", "aire", Direction::LOWERS, 26.0f, 1.0f)},
                          fases_vege())
            .empty());
}

TEST_CASE("co2 reconfigurar: el pulso en curso y la espera siguen tras reaplicar la config") {
  Bench b;
  Controller ctrl(co2_controller());  // pulso 5 s, espera 60 s, objetivo 1200, banda 100
  CHECK(demand(b.feed(ctrl, "co2a/co2", 1000.0f), "co2_valvula"));  // arranca el pulso
  Controller reaplicado(co2_controller());
  reaplicado.inherit_state(ctrl);
  b.now += 5000;  // el pulso de 5 s se cumplió: entra en la espera de la mezcla, no pulsa de nuevo
  const ControllerStep s = b.feed(reaplicado, "co2a/co2", 1000.0f);
  CHECK(s.why == ControllerWhy::CO2_WAIT);
  CHECK(!demand(s, "co2_valvula"));
}

TEST_CASE("ambiente sin salidas: no pide nada y dice en banda o fuera de banda") {
  Bench b;
  ControllerConfig c;
  c.id = "temp";
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {25.0f, 21.0f}}};
  c.band = 1.5f;
  Controller ctrl(c);
  ControllerStep s = b.feed(ctrl, "clima1/temp", 25.75f);  // borde superior incluido: 25 + 1.5/2
  CHECK(s.active);
  CHECK(s.demands.empty());
  CHECK(s.why == ControllerWhy::IN_BAND);
  s = b.feed(ctrl, "clima1/temp", 25.76f);  // más de media banda: afuera
  CHECK(s.why == ControllerWhy::OUT_OF_BAND);
  CHECK(std::string(to_string(s.why)) == "out_of_band");
  s = b.feed(ctrl, "clima1/temp", 23.0f);
  CHECK(s.why == ControllerWhy::OUT_OF_BAND);
  s = b.feed(ctrl, "clima1/temp", 24.25f);  // borde inferior incluido
  CHECK(s.why == ControllerWhy::IN_BAND);
}

TEST_CASE("higrostato: seco del otro lado de la banda, con el deshumidificador apagado, dice fuera de banda") {
  Bench b;
  Controller ctrl(hygrostat());
  ControllerStep s = b.feed(ctrl, "clima1/rh", 44.0f);
  CHECK(!demand(s, "deshumidificador"));
  CHECK(s.why == ControllerWhy::OUT_OF_BAND);
  s = b.feed(ctrl, "clima1/rh", 52.0f);
  CHECK(s.why == ControllerWhy::IN_BAND);
}
