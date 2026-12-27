// Iluminación sin Room: alimentación, forma de las órdenes y nivel automático con entradas armadas a mano.
#include "fakes.h"
#include "harness.h"
#include "lighting.h"

using namespace cp;
using cptest::at;

namespace {

Phase vege(int pct) {
  Phase phase;
  phase.name = "vege";
  phase.light_minutes = 18 * 60;  // 06:00 a 00:00
  phase.light_pct = pct;
  return phase;
}

Lighting por_horario(const Phase &phase) {
  Lighting lighting;
  lighting.configure(LightingSetup{});
  lighting.set_schedule(schedule_of(phase));
  return lighting;
}

LightPowerView alimentacion(bool known, bool on) {
  LightPowerView power;
  power.listed = true;
  power.has_dimmer = true;
  power.known = known;
  power.on = on;
  return power;
}

Resolution prendida_por(Owner owner, const char *cause) {
  Resolution r;
  r.known = true;
  r.on = true;
  r.owner = owner;
  r.cause = cause;
  return r;
}

const LightOutput kDimmer{false, true, true};
const LightOutput kPower{true, false, true};

// Vista ON a las 10:00 y diez minutos sin oír al nodo; `antes` corre justo después de verla ON. La conexión nueva entra
// a las 10:10 (601 s).
template <typename F> Lighting tras_hueco(const Phase &phase, F antes) {
  Lighting l = por_horario(phase);
  l.sense(at(10, 0), 1000, NAN, phase);
  l.plan_power(alimentacion(true, true), at(10, 0), 1000);
  CHECK(!l.note_power_stream(7, at(10, 0), 1000));
  CHECK(!l.note_power_report(true, true));
  antes(l);
  for (int s = 1; s <= 600; ++s) l.plan_power(alimentacion(true, true), at(10, 0, s), 1000 + s * 1000);
  CHECK(!l.note_power_stream(8, at(10, 10), 601000));
  return l;
}
void nada(Lighting &) {}

}  // namespace

TEST_CASE("iluminación: con la luz prendida y la alimentación apagada prepara; al prender pide el nivel") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.sense(at(10, 0), 1000, NAN, phase);
  l.level_done();
  LightPowerStep step = l.plan_power(alimentacion(true, false), at(10, 0), 1000);
  CHECK(l.preparing());
  CHECK(step.dispatch_power);
  CHECK(!step.prepared);
  CHECK(l.dims_held());
  Resolution dim = prendida_por(Owner::CONTROLLER, "luz:horario");
  CHECK(l.shape(kDimmer, false, dim));
  CHECK(!dim.on);
  CHECK_EQ(dim.cause, std::string("Preparando luces"));
  Resolution power;
  CHECK(l.shape(kPower, false, power));
  CHECK(power.on);
  CHECK_EQ(power.cause, std::string("preparar luces"));

  step = l.plan_power(alimentacion(true, true), at(10, 0, 1), 2000);
  CHECK(!l.preparing());
  CHECK(step.prepared);
  CHECK(l.level_due());
  CHECK(!l.dims_held());
}

TEST_CASE("iluminación: sin reporte espera 60 s sin tocar el dimmer, salvo un corte de regla") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.sense(at(10, 0), 1000, NAN, phase);
  l.plan_power(alimentacion(false, false), at(10, 0), 1000);
  CHECK(!l.preparing());
  CHECK(l.dims_held());
  Resolution dim = prendida_por(Owner::CONTROLLER, "luz:horario");
  CHECK(!l.shape(kDimmer, false, dim));
  CHECK(dim.on);
  CHECK(dim.owner == Owner::CONTROLLER);
  CHECK_EQ(dim.cause, std::string("luz:horario"));
  // El OFF pendiente sale igual que entró: no se apaga ni se reescribe la causa.
  CHECK(l.shape(kDimmer, true, dim));
  CHECK(dim.on);
  CHECK(dim.owner == Owner::CONTROLLER);
  CHECK_EQ(dim.cause, std::string("luz:horario"));
  Resolution cut;
  cut.known = true;
  cut.on = false;
  cut.owner = Owner::RULE;
  cut.cause = "regla:corte";
  CHECK(l.shape(kDimmer, false, cut));
  CHECK(cut.known);
  CHECK(!cut.on);
  CHECK(cut.owner == Owner::RULE);
  CHECK_EQ(cut.cause, std::string("regla:corte"));

  l.sense(at(10, 1), 1000 + kLightPowerObservationWaitMs, NAN, phase);
  l.plan_power(alimentacion(false, false), at(10, 1), 1000 + kLightPowerObservationWaitMs);
  CHECK(l.preparing());
}

TEST_CASE("iluminación: un silencio con la alimentación vista prendida no apaga el dimmer") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.sense(at(10, 0), 1000, NAN, phase);
  l.plan_power(alimentacion(true, true), at(10, 0), 1000);
  CHECK(!l.preparing());
  // El nodo enmudece (o el master no lo escucha): el último estado vale, no se prepara.
  l.plan_power(alimentacion(false, false), at(10, 5), 301000);
  CHECK(!l.preparing());
  Resolution dim = prendida_por(Owner::CONTROLLER, "luz:horario");
  CHECK(l.shape(kDimmer, false, dim));
  CHECK(dim.on);
  // Un reporte de alimentación apagada sí prepara.
  l.plan_power(alimentacion(true, false), at(10, 6), 361000);
  CHECK(l.preparing());
  // Y si después enmudece, sigue preparando: lo último que se supo es que estaba apagada.
  l.plan_power(alimentacion(false, false), at(10, 7), 421000);
  CHECK(l.preparing());
}

TEST_CASE("iluminación: el anticipo prende la alimentación sólo dentro de su ventana") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.set_advance(true, 120);
  // Con sensor de luz, para que el corte nocturno no despache: acá sólo cuenta el anticipo.
  LightPowerView power = alimentacion(true, false);
  power.watched = true;
  l.sense(at(5, 57), 1000, NAN, phase);
  CHECK(!l.plan_power(power, at(5, 57), 1000).dispatch_power);
  CHECK(l.plan_power(power, at(5, 58), 61000).dispatch_power);
  l.set_advance(false, 0);
  CHECK(!l.plan_power(power, at(5, 59), 121000).dispatch_power);
}

TEST_CASE("iluminación: con dimmer y sensor de luz, de noche la alimentación sin dueño queda como está") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  LightPowerView power = alimentacion(true, true);
  power.watched = true;
  l.sense(at(2, 0), 1000, NAN, phase);
  CHECK(!l.plan_power(power, at(2, 0), 1000).dispatch_power);
  CHECK(!l.plan_power(power, at(3, 0), 3601000).dispatch_power);
  Resolution nobody;
  CHECK(!l.shape(kPower, false, nobody));
}

TEST_CASE("iluminación: sin sensor de luz, de noche la alimentación se corta al terminar la rampa") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.sense(at(0, 0), 1000, NAN, phase);
  // Sin la rampa del nodo, la de fábrica (60 s) y el margen.
  CHECK(!l.plan_power(alimentacion(true, true), at(0, 0), 1000).dispatch_power);
  CHECK(!l.plan_power(alimentacion(true, true), at(0, 1), 1000 + 69000).dispatch_power);
  CHECK(l.plan_power(alimentacion(true, true), at(0, 1), 1000 + 70000).dispatch_power);
  Resolution nobody;
  CHECK(l.shape(kPower, false, nobody));
  CHECK(nobody.known && !nobody.on);
  CHECK_EQ(nobody.cause, std::string("luz:horario"));
  // Un manual (o una regla) prendida de noche manda más que el corte.
  Resolution manual = prendida_por(Owner::MANUAL, "manual");
  CHECK(l.shape(kPower, false, manual));
  CHECK(manual.on);
}

TEST_CASE("iluminación: el corte nocturno espera la rampa que mostró el nodo") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.set_ramp_s(300);
  l.sense(at(0, 0), 1000, NAN, phase);
  CHECK(!l.plan_power(alimentacion(true, true), at(0, 0), 1000).dispatch_power);
  CHECK(!l.plan_power(alimentacion(true, true), at(0, 5), 1000 + 309000).dispatch_power);
  CHECK(l.plan_power(alimentacion(true, true), at(0, 5), 1000 + 310000).dispatch_power);
}

TEST_CASE("iluminación: sin dimmer, la alimentación sigue el horario: de día prende y de noche corta") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  LightPowerView power = alimentacion(true, false);
  power.has_dimmer = false;
  power.watched = true;  // con sensor igual: sin dimmer, nada la apagaría de noche
  l.sense(at(10, 0), 1000, NAN, phase);
  CHECK(l.plan_power(power, at(10, 0), 1000).dispatch_power);
  CHECK(!l.preparing());
  Resolution nobody;
  CHECK(l.shape(kPower, false, nobody));
  CHECK(nobody.on);
  CHECK_EQ(nobody.cause, std::string("luz:horario"));
  power.on = true;
  l.sense(at(0, 0), 2000, NAN, phase);
  CHECK(l.plan_power(power, at(0, 0), 2000).dispatch_power);
  Resolution noche;
  CHECK(l.shape(kPower, false, noche));
  CHECK(noche.known && !noche.on);
}

TEST_CASE("iluminación: mantenimiento corta alimentación y luces, y al salir pide el nivel") {
  const Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.sense(at(10, 0), 1000, NAN, phase);
  l.level_done();
  CHECK(l.set_maintenance(true));
  CHECK(!l.set_maintenance(true));
  const LightPowerStep step = l.plan_power(alimentacion(true, true), at(10, 0), 1000);
  CHECK(step.dispatch_power && step.dispatch_lights);
  Resolution dim = prendida_por(Owner::MANUAL, "manual");
  CHECK(l.shape(kDimmer, false, dim));
  CHECK(!dim.on);
  CHECK_EQ(dim.cause, std::string("Alimentación cortada (mantenimiento) · Reanudar"));
  Resolution rele = prendida_por(Owner::CONTROLLER, "luz:horario");
  CHECK(l.shape(LightOutput{false, false, true}, false, rele));
  CHECK_EQ(rele.cause, std::string("Alimentación cortada (mantenimiento)"));
  CHECK(l.set_maintenance(false));
  CHECK(l.level_due());
}

TEST_CASE("iluminación: un OFF de la alimentación es un corte sólo si lo vio ON en la misma conexión") {
  Lighting l;
  CHECK(!l.note_power_report(true, false));  // sin conexión seguida
  CHECK(!l.note_power_stream(7));
  CHECK(!l.note_power_report(true, false));  // no la vio ON
  CHECK(!l.note_power_report(true, true));
  l.power_sent(false);
  CHECK(!l.note_power_report(true, false));  // la apagó el master
  CHECK(!l.note_power_report(true, true));
  CHECK(l.note_power_report(true, false));
  CHECK(l.maintenance());
  CHECK(l.note_power_stream(8));  // conexión nueva con mantenimiento: olvidar lo mandado
  CHECK(!l.note_power_report(false, false));  // sin alimentación configurada
}

TEST_CASE("iluminación: apagada y prendida por el master en la misma conexión, el OFF que repite mientras escalona no corta") {
  Lighting l;
  CHECK(!l.note_power_stream(7));
  CHECK(!l.note_power_report(true, true));
  l.power_sent(false);
  CHECK(!l.note_power_report(true, false));
  l.power_sent(true);
  CHECK(!l.note_power_report(true, false));  // a los 65 s
  CHECK(!l.note_power_report(true, false));  // a los 130 s
  CHECK(!l.maintenance());
  CHECK(!l.note_power_report(true, true));   // a los 180 s, con las cuatro prendidas
  CHECK(l.note_power_report(true, false));   // éste sí es un corte en el equipo
}

TEST_CASE("iluminación: el OFF que pidió el master no corta aunque llegue después de Reanudar o de un ON repetido") {
  Lighting tarde;
  CHECK(!tarde.note_power_stream(7));
  CHECK(!tarde.note_power_report(true, true));
  tarde.power_sent(false);
  tarde.power_sent(true);  // «Reanudar» antes de que llegue el aviso
  CHECK(!tarde.note_power_report(true, false));
  CHECK(!tarde.maintenance());
  CHECK(!tarde.note_power_report(true, true));
  CHECK(tarde.note_power_report(true, false));  // éste sí es un corte en el equipo

  Lighting cruzado;
  CHECK(!cruzado.note_power_stream(7));
  CHECK(!cruzado.note_power_report(true, true));
  cruzado.power_sent(false);
  CHECK(!cruzado.note_power_report(true, true));  // el estado que repite salió antes de recibir la orden
  CHECK(!cruzado.note_power_report(true, false));
  CHECK(!cruzado.maintenance());
}

TEST_CASE("iluminación: apagada al volver de un hueco de día, no sale un ON hasta saber si el nodo se reinició") {
  const Phase phase = vege(55);
  Lighting l = tras_hueco(phase, nada);
  CHECK(!l.note_power_report(true, false));
  l.plan_power(alimentacion(true, false), at(10, 10, 1), 602000);
  Resolution power;
  CHECK(!l.shape(kPower, false, power));
  Resolution regla = prendida_por(Owner::RULE, "regla:fuga");
  regla.on = false;
  CHECK(l.shape(kPower, false, regla));  // un corte de regla sale igual
  CHECK(!regla.on);
  CHECK(l.note_power_uptime(50000));
  CHECK(l.maintenance());
  l.plan_power(alimentacion(true, false), at(10, 10, 2), 603000);
  power = Resolution{};
  CHECK(l.shape(kPower, false, power));
  CHECK(!power.on);
}

TEST_CASE("iluminación: sin uptime la espera termina a los 90 s de la conexión nueva y el ON vuelve a salir") {
  const Phase phase = vege(55);
  Lighting l = tras_hueco(phase, nada);
  CHECK(!l.note_power_report(true, false));
  CHECK(!l.note_power_uptime(NAN));
  for (int s = 1; s <= 90; ++s) {
    l.plan_power(alimentacion(true, false), at(10, 10, s), 601000 + s * 1000);
    Resolution power;
    CHECK_EQ(l.shape(kPower, false, power), s >= 90);
  }
  CHECK(!l.note_power_uptime(50000));
  CHECK(!l.maintenance());
}

TEST_CASE("iluminación: un OFF del master, otro horario o un reinicio explican el OFF que se encuentra tras el hueco") {
  const Phase phase = vege(55);
  const auto corte = [](Lighting l) {
    const bool off = l.note_power_report(true, false);
    return l.note_power_uptime(50000) || off;
  };
  CHECK(corte(tras_hueco(phase, nada)));
  CHECK(!corte(tras_hueco(phase, [](Lighting &l) { l.power_sent(false); })));
  CHECK(!corte(tras_hueco(phase, [](Lighting &l) {
    l.power_sent(false);
    l.power_sent(true);  // «Reanudar», y el hueco empieza antes de volver a verla
  })));
  CHECK(!corte(tras_hueco(phase, [](Lighting &l) {
    l.power_sent(false);  // no llegó, y una conexión nueva la muestra prendida: el master la sigue queriendo apagada
    l.note_power_stream(9, at(10, 0), 1000);
    l.note_power_report(true, true);
  })));
  CHECK(corte(tras_hueco(phase, [](Lighting &l) {
    l.power_sent(false);  // no llegó
    l.power_sent(true);
    l.note_power_report(true, true);
  })));
  CHECK(!corte(tras_hueco(phase, [](Lighting &l) { l.set_schedule(LightSchedule{7 * 60, 17 * 60}); })));
  CHECK(!corte(tras_hueco(phase, [](Lighting &l) {
    LightingSetup sensor;
    sensor.mode = LightMode::SENSOR;
    l.configure(sensor);  // por sensor, el nodo no recibe horario
    l.configure(LightingSetup{});
  })));
  Lighting apagada = tras_hueco(phase, nada);
  apagada.power_sent(false);
  CHECK(!corte(apagada));
  Lighting reiniciado = tras_hueco(phase, nada);
  reiniciado.power_node_restarted();
  CHECK(!corte(reiniciado));
  // Otra caída sin decidir a las 10:10: el hueco sigue empezando a las 10:00, y el nodo que arrancó 10:05 se reinició.
  for (const float up_s : {320.0f, 50000.0f}) {
    Lighting otra = tras_hueco(phase, nada);
    CHECK(!otra.note_power_report(true, false));
    CHECK(!otra.note_power_stream(9, at(10, 10, 20), 621000));
    CHECK(!otra.note_power_report(true, false));
    CHECK_EQ(otra.note_power_uptime(up_s), up_s > 1000.0f);
  }
}

TEST_CASE("iluminación: nivel automático, regla sobre fase; prender o cambiar la fase suelta la regla") {
  Phase phase = vege(55);
  Lighting l = por_horario(phase);
  l.sense(at(5, 0), 1000, NAN, phase);
  CHECK_EQ(l.automatic_level(phase).pct, -1);  // a oscuras la fase no da nivel
  l.hold_rule_level(40);
  CHECK_EQ(l.automatic_level(phase).pct, 40);
  CHECK_EQ(std::string(l.automatic_level(phase).source), std::string("regla"));
  l.level_done();
  CHECK(l.sense(at(6, 0), 2000, NAN, phase) == LightEvent::TURNED_ON);
  CHECK(l.level_due());
  CHECK_EQ(l.automatic_level(phase).pct, 55);
  CHECK_EQ(std::string(l.automatic_level(phase).source), std::string("fase"));
  l.hold_rule_level(40);
  l.level_done();
  phase.light_pct = 70;
  l.sense(at(6, 0, 1), 3000, NAN, phase);
  CHECK(l.level_due());
  CHECK_EQ(l.automatic_level(phase).pct, 70);
}

TEST_CASE("iluminación: un nivel manual que se termina pide el automático") {
  Lighting l;
  l.track_manual_level(true);
  CHECK(!l.level_due());
  l.track_manual_level(false);
  CHECK(l.level_due());
}

TEST_CASE("iluminación: por sensor no prepara y el día de rampa sale del amanecer del lux") {
  Phase phase = vege(55);
  phase.started_on = "1970-01-01";
  Lighting l;
  LightingSetup setup;
  setup.mode = LightMode::SENSOR;
  setup.sensor_key = "clima/lux";
  l.configure(setup);
  l.sense(at(6, 0, 0, 3), 1000, 2000, phase);
  CHECK(l.light().state() == LightState::ON);
  CHECK(!l.plan_power(alimentacion(true, false), at(6, 0, 0, 3), 1000).dispatch_power);
  CHECK_EQ(l.ramp_day(phase, at(6, 0, 0, 3)), 3);
  CHECK_EQ(l.automatic_level(phase).pct, -1);
  setup.sensor_key = "otro/lux";
  l.configure(setup);
  CHECK_EQ(l.ramp_day(phase, at(7, 0, 0, 3)), 0);  // otro sensor: se olvida el último amanecer
}
