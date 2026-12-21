#include <algorithm>
#include <cmath>

#include "harness.h"
#include "room_sim.h"
#include "rules.h"

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

Rule rule(const std::string &id, const Trigger &trigger, std::vector<Action> actions,
          std::vector<Condition> conditions = {}) {
  Rule r;
  r.id = id;
  r.name = id;
  r.trigger = trigger;
  r.actions = std::move(actions);
  r.conditions = std::move(conditions);
  return r;
}

Trigger light_trigger(bool on, int32_t offset_min) {
  Trigger t;
  t.kind = TriggerKind::LIGHT;
  t.light_on = on;
  t.offset_min = offset_min;
  return t;
}

Action switch_action(const std::string &output, bool on, uint32_t duration_ms = 0) {
  Action a;
  a.kind = ActionKind::SWITCH;
  a.output = output;
  a.on = on;
  a.duration_ms = duration_ms;
  return a;
}

Action notify(const std::string &text) {
  Action a;
  a.kind = ActionKind::NOTIFY;
  a.text = text;
  return a;
}

// Avisos con este texto: el riego avisa además de su bomba sin flujo (el Sim no publica flujo), que no es de la regla.
size_t avisos(const cptest::Sim &sim, const std::string &text) {
  size_t n = 0;
  for (const std::string &t : sim.notifier.texts)
    if (t == text) n++;
  return n;
}

ControllerConfig hygrostat() {
  ControllerConfig c;
  c.id = "hr";
  c.variable = Variable::RH;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {60.0f, 60.0f}}};
  c.band = 5.0f;
  c.outputs = {{"deshumidificador", Direction::LOWERS}};
  return c;
}

}  // namespace

TEST_CASE("ejemplo: cuando se apagan las luces -> hacer X") {
  Sim sim;
  RoomConfig c;
  // X = prender el extractor 15 min.
  c.rules = {rule("apagado", light_trigger(false, 0), {switch_action("potencia1/extractor", true, 15U * 60U * 1000U)})};
  sim.room.configure(c);  // vege: luces 06:00-24:00
  sim.start_at(23 * H + 50 * M);
  sim.run_until(24 * H + 30 * M);
  CHECK_EQ(sim.when("potencia1/extractor", true), 24 * H);           // 00:00:00 del día siguiente
  CHECK_EQ(sim.when("potencia1/extractor", false), 24 * H + 15 * M);  // se apaga solo
  CHECK_EQ(sim.cause_of("potencia1/extractor", true), std::string("regla:apagado"));
}

TEST_CASE("ejemplo: 60 min antes de que prendan las luces -> prender 5 min") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  c.rules = {rule("pre-luz", light_trigger(true, -60), {switch_action("potencia1/extractor", true, 5U * 60U * 1000U)})};
  sim.room.configure(c);  // luces prenden 06:00
  sim.start_at(4 * H);
  sim.run_until(6 * H + 30 * M);
  CHECK_EQ(sim.when("potencia1/extractor", true), 5 * H);
  CHECK_EQ(sim.when("potencia1/extractor", false), 5 * H + 5 * M);
  CHECK_EQ(sim.when("potencia1/extractor", true, 1), -1);  // una vez por ciclo
  CHECK_EQ(sim.cause_of("potencia1/extractor", true), std::string("regla:pre-luz"));
}

TEST_CASE("ejemplo en modo sensor: 60 min antes, con el ciclo observado de ayer") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.rules = {rule("pre-luz", light_trigger(true, -60), {switch_action("potencia1/extractor", true, 5U * 60U * 1000U)})};
  sim.room.configure(c);
  // Timer externo: luces 07:00-19:00. Sin hora válida: el sensor alcanza.
  sim.time_valid = false;
  sim.each_second = [](Sim &s) {
    const int64_t sod = s.s % (24 * H);
    s.room.on_sensor("luz1/lux", sod >= 7 * H && sod < 19 * H ? 40000.0f : 0.0f, s.ms());
  };
  sim.start_at(3 * H);
  sim.run_until(24 * H + 8 * H);  // ve prender el día 0 a las 07:00 y prevé el día 1
  CHECK_EQ(sim.when("potencia1/extractor", true), 24 * H + 6 * H);
}

TEST_CASE("reglas: sostenido N min") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "clima1/rh";
  t.compare = Compare::ABOVE;
  t.value = 70.0f;
  t.sustain_ms = 10U * 60U * 1000U;
  c.rules = {rule("hr-alta", t, {notify("HR alta 10 min")})};
  sim.room.configure(c);
  float rh = 75.0f;
  sim.each_second = [&rh](Sim &s) { s.room.on_sensor("clima1/rh", rh, s.ms()); };
  sim.start_at(12 * H);
  sim.run_until(12 * H + 9 * M);
  rh = 65.0f;  // baja antes de los 10 min: se rearma
  sim.run_until(12 * H + 10 * M);
  rh = 75.0f;
  sim.run_until(12 * H + 19 * M);
  CHECK_EQ(sim.notifier.texts.size(), 0U);
  sim.run_until(12 * H + 20 * M + 1);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
  sim.run_until(13 * H);
  CHECK_EQ(sim.notifier.texts.size(), 1U);  // flanco: no repite mientras siga alta
}

// La web guarda «la puerta se abre» como umbral 0,5 sobre el binary_sensor (0/1): dispara en cada apertura, no
// mientras siga abierta, y la puerta ya abierta al arrancar no cuenta como apertura.
TEST_CASE("reglas: la puerta se abre (binario 0/1 contra 0,5) dispara en cada apertura") {
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "potencia/puerta";
  t.compare = Compare::ABOVE;
  t.value = 0.5f;
  RulesEngine engine;
  engine.set_rules({rule("puerta", t, {})});
  SignalTable signals;
  RuleContext ctx;
  ctx.signals = &signals;
  int disparos = 0;
  for (const float puerta : {1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f}) {
    ctx.now_ms += 1000;
    signals.set("potencia/puerta", puerta, ctx.now_ms);
    disparos += static_cast<int>(engine.evaluate(ctx).size());
  }
  CHECK_EQ(disparos, 2);  // abierta al arrancar no cuenta; dos aperturas, sin repetir mientras sigue abierta
}

// En la sala: la puerta con su rol llega a las señales y la regla la ve. La segunda apertura dispara la regla,
// pero un aviso con el mismo texto lo silencia el anti-repetición: por eso acá se cuenta sólo la primera.
TEST_CASE("reglas: en la sala, la puerta con rol dispara la regla al abrirse") {
  Sim sim;
  RoomConfig c;
  c.roles["puerta"] = {"potencia/puerta"};
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "potencia/puerta";
  t.compare = Compare::ABOVE;
  t.value = 0.5f;
  c.rules = {rule("puerta", t, {notify("Se abrió la puerta")})};
  sim.room.configure(c);
  float puerta = 1.0f;  // abierta al arrancar
  sim.each_second = [&puerta](Sim &s) { s.room.on_sensor("potencia/puerta", puerta, s.ms()); };
  const auto aperturas = [&sim] {
    return static_cast<int>(std::count(sim.notifier.texts.begin(), sim.notifier.texts.end(), std::string("Se abrió la puerta")));
  };
  sim.start_at(12 * H);
  sim.run_until(12 * H + 1 * M);
  CHECK_EQ(aperturas(), 0);  // ya estaba abierta: no es una apertura
  puerta = 0.0f;
  sim.run_until(12 * H + 2 * M);
  puerta = 1.0f;
  sim.run_until(12 * H + 2 * M + 2);
  CHECK_EQ(aperturas(), 1);
  sim.run_until(12 * H + 5 * M);
  CHECK_EQ(aperturas(), 1);  // sigue abierta: no repite
}

TEST_CASE("reglas: sostenido de rampa de luces = rampa + 1 min, con 2 min de mínimo") {
  CHECK_EQ(ramp_sustain_ms(60), 2U * 60000U);  // rampa de fábrica
  CHECK_EQ(ramp_sustain_ms(61), 3U * 60000U);  // 61 s redondea a 2 min, más 1
  CHECK_EQ(ramp_sustain_ms(300), 6U * 60000U);
  CHECK_EQ(ramp_sustain_ms(5), 2U * 60000U);   // mínimo
  CHECK_EQ(ramp_sustain_ms(0), 2U * 60000U);   // rampa no conocida todavía
  Trigger a, b;
  a.sustain_ramp = false;
  b.sustain_ramp = true;
  CHECK(!same_trigger(a, b));  // cambiar la casilla cuenta como cambio del "Cuando"
}

TEST_CASE("reglas: sostenido de rampa dispara a rampa + 1 min del master") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "clima1/lux";
  t.compare = Compare::ABOVE;
  t.value = 1000.0f;
  t.sustain_ramp = true;
  c.rules = {rule("fuga", t, {notify("Fuga de luz")})};
  sim.room.configure(c);
  sim.room.set_light_ramp_s(300);  // rampa 5 min: sostenido 6 min
  float lux = 500.0f;
  sim.each_second = [&lux](Sim &s) { s.room.on_sensor("clima1/lux", lux, s.ms()); };
  sim.start_at(23 * H);
  sim.run_until(23 * H + 1 * M);
  lux = 1500.0f;  // cruza a las 23 h 1 min
  sim.run_until(23 * H + 6 * M + 59);
  CHECK_EQ(sim.notifier.texts.size(), 0U);  // 5 min 59 s: todavía no
  sim.run_until(23 * H + 7 * M + 1);
  CHECK_EQ(sim.notifier.texts.size(), 1U);  // 6 min después del cruce
}

TEST_CASE("reglas: bajar la rampa acorta el sostenido sin tocar la regla") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "clima1/lux";
  t.compare = Compare::ABOVE;
  t.value = 1000.0f;
  t.sustain_ramp = true;
  c.rules = {rule("fuga", t, {notify("Fuga de luz")})};
  sim.room.configure(c);
  sim.room.set_light_ramp_s(300);
  float lux = 500.0f;
  sim.each_second = [&lux](Sim &s) { s.room.on_sensor("clima1/lux", lux, s.ms()); };
  sim.start_at(23 * H);
  sim.run_until(23 * H + 1 * M);
  lux = 1500.0f;  // cruza a las 23 h 1 min
  sim.run_until(23 * H + 4 * M);
  CHECK_EQ(sim.notifier.texts.size(), 0U);  // 3 min de 6: todavía no
  sim.room.set_light_ramp_s(60);            // rampa de fábrica: sostenido 2 min, ya cumplido
  sim.run_until(23 * H + 4 * M + 5);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

TEST_CASE("reglas: el primer dato válido fija base tras un tick sin señal") {
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "s";
  t.compare = Compare::ABOVE;
  t.value = 10.0f;
  RulesEngine engine;
  engine.set_rules({rule("r", t, {})});
  SignalTable signals;
  RuleContext ctx;
  ctx.signals = &signals;
  CHECK(engine.evaluate(ctx).empty());  // Aún no existe una lectura válida.
  signals.set("s", 11.0f, 1);
  ctx.now_ms = 1;
  CHECK(engine.evaluate(ctx).empty());  // La primera lectura sólo fija la base.
  signals.set("s", 9.0f, 2);
  ctx.now_ms = 2;
  CHECK(engine.evaluate(ctx).empty());  // Cruza la histéresis y rearma.
  signals.set("s", 11.0f, 3);
  ctx.now_ms = 3;
  CHECK_EQ(engine.evaluate(ctx).size(), 1U);
}

TEST_CASE("reglas: un sensor puede disparar una salida (decisión 99)") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "maceta1/humedad";
  t.compare = Compare::BELOW;
  t.value = 30.0f;
  c.rules = {rule("seco", t, {switch_action("potencia1/extractor", true, 3U * 60U * 1000U)})};
  sim.room.configure(c);
  float moisture = 40.0f;
  sim.each_second = [&moisture](Sim &s) { s.room.on_sensor("maceta1/humedad", moisture, s.ms()); };
  sim.start_at(14 * H);
  sim.run_until(14 * H + 60);
  CHECK_EQ(sim.when("potencia1/extractor", true), -1);
  moisture = 25.0f;
  sim.run_until(14 * H + 70);
  CHECK_EQ(sim.when("potencia1/extractor", true), 14 * H + 61);
}

TEST_CASE("reglas: a una hora del día, una vez por día, y un salto de hora no dispara") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60 + 30;
  c.rules = {rule("0830", t, {notify("son las 8:30")})};
  sim.room.configure(c);
  sim.start_at(8 * H);
  sim.run_until(24 * H + 9 * H);
  CHECK_EQ(sim.notifier.texts.size(), 2U);

  Sim jump;
  jump.room.configure(c);
  jump.start_at(8 * H + 20 * M);
  jump.start_at(8 * H + 40 * M);  // la hora saltó 20 min (sincronización)
  jump.run_until(8 * H + 50 * M);
  CHECK_EQ(jump.notifier.texts.size(), 0U);

  Sim no_time;
  no_time.room.configure(c);
  no_time.time_valid = false;
  no_time.start_at(8 * H);
  no_time.run_until(9 * H);
  CHECK_EQ(no_time.notifier.texts.size(), 0U);
}

// La hora llega después del objetivo (arranque sin internet): el disparo de las 08:00 tiene que correr igual
// cuando llega la hora, una sola vez.
TEST_CASE("reglas: la hora llega tarde (arranque sin hora) y el riego de las 8 no se pierde") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.time_valid = false;
  sim.start_at(7 * H + 50 * M);
  sim.run_until(8 * H + 10 * M);  // sin hora hasta las 08:10
  sim.time_valid = true;
  sim.run_until(8 * H + 11 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

// Control del caso anterior: con hora desde 07:50 el riego de las 8 sí dispara.
TEST_CASE("reglas: control, hora válida desde 07:50 dispara el riego de las 8") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.start_at(7 * H + 50 * M);
  sim.run_until(8 * H + 11 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

// Reinicio con hora válida después de las 8: no hubo hora que llegara tarde, así que no se repite el riego.
TEST_CASE("reglas: reinicio con hora válida después de las 8 no repite el riego") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.start_at(10 * H);
  sim.run_until(10 * H + 5 * M);
  CHECK_EQ(sim.notifier.texts.size(), 0U);
}

// Corte de hora después de arrancar con hora válida: no es hora tardía, así que no repite el riego de las 8.
TEST_CASE("reglas: corte de hora después de arrancar con hora no repite el riego de las 8") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.start_at(10 * H);
  sim.run_until(10 * H + 5 * M);
  sim.time_valid = false;
  sim.run_until(10 * H + 10 * M);
  sim.time_valid = true;
  sim.run_until(10 * H + 11 * M);
  CHECK_EQ(sim.notifier.texts.size(), 0U);
}

// Una regla de hora corre tarde aunque las luces estén apagadas: no hay pendiente que confirmar.
TEST_CASE("reglas: una regla de hora con luces apagadas corre tarde") {
  Sim sim;
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("prende luces")})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("luz1/lux", 0.0f, s.ms()); };  // luces apagadas
  sim.time_valid = false;
  sim.start_at(7 * H + 50 * M);
  sim.run_until(8 * H + 10 * M);
  sim.time_valid = true;
  sim.run_until(8 * H + 11 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

// Control: con hora real y en punto, con luces apagadas la regla de las 8 corre como hoy.
TEST_CASE("reglas: control, hora real en punto con luces apagadas corre la regla de las 8") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("luz1/lux", 0.0f, s.ms()); };  // luces apagadas
  sim.start_at(7 * H + 59 * M + 50);
  sim.run_until(8 * H + 1 * M);
  CHECK_EQ(avisos(sim, "riego 8"), 1U);
}

// Control: una regla que no riega con hora estimada en punto corre aunque las luces estén apagadas.
TEST_CASE("reglas: control, regla de hora con hora estimada en punto corre con luces apagadas") {
  Sim sim;
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("prende luces")})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("luz1/lux", 0.0f, s.ms()); };  // luces apagadas
  sim.est = true;
  sim.start_at(7 * H + 59 * M + 50);
  sim.run_until(8 * H + 1 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

TEST_CASE("reglas: condiciones Si (luces, fase, entre horas, sensor, equipo)") {
  // Una regla por condición, así cada una se puede ver fallar sola.
  Trigger every;
  every.kind = TriggerKind::INTERVAL;
  every.every_ms = 1000;
  Condition lights;
  lights.kind = ConditionKind::LIGHTS;
  lights.on = true;
  Condition phase;
  phase.kind = ConditionKind::PHASE;
  phase.phase = "flora";
  Condition between;
  between.kind = ConditionKind::TIME_BETWEEN;
  between.from_min = 22 * 60;
  between.to_min = 2 * 60;  // cruza medianoche
  Condition sensor;
  sensor.kind = ConditionKind::SENSOR;
  sensor.key = "clima1/temp";
  sensor.compare = Compare::ABOVE;
  sensor.value = 28.0f;
  Condition device;
  device.kind = ConditionKind::DEVICE;
  device.output = "potencia1/aire";
  device.on = false;
  RulesEngine engine;
  engine.set_rules({rule("luces", every, {}, {lights}), rule("fase", every, {}, {phase}),
                    rule("franja", every, {}, {between}), rule("sensor", every, {}, {sensor}),
                    rule("equipo", every, {}, {device})});

  Light light;
  light.set_schedule({20 * 60, 12 * 60});  // 20:00-08:00
  SignalTable signals;
  std::map<std::string, bool> devices{{"potencia1/aire", false}};
  std::string phase_name = "flora";
  float temp = 29.0f;

  // Devuelve qué reglas dispararon, como "luces,fase,..." en orden.
  auto run = [&](int64_t second) {
    const WallTime w = cptest::at_second(second);
    const uint32_t ms = static_cast<uint32_t>(second * 1000);
    light.update(w, ms, NAN);
    signals.set("clima1/temp", temp, ms);
    RuleContext ctx;
    ctx.wall = w;
    ctx.now_ms = ms;
    ctx.light = &light;
    ctx.phase = &phase_name;
    ctx.signals = &signals;
    ctx.devices = &devices;
    std::string out;
    for (size_t i : engine.evaluate(ctx))
      out += (out.empty() ? "" : ",") + engine.rules()[i].id;
    return out;
  };

  run(23 * H);
  CHECK_EQ(run(23 * H + 1), std::string("luces,fase,franja,sensor,equipo"));
  CHECK_EQ(run(24 * H + 1 * H), std::string("luces,fase,franja,sensor,equipo"));  // 01:00, adentro de 22-02
  CHECK_EQ(run(24 * H + 3 * H), std::string("luces,fase,sensor,equipo"));         // 03:00: fuera de la franja
  CHECK_EQ(run(24 * H + 10 * H), std::string("fase,sensor,equipo"));               // 10:00: luces apagadas
  temp = 27.0f;
  CHECK_EQ(run(24 * H + 10 * H + 1), std::string("fase,equipo"));                 // el sensor no pasa el umbral
  devices["potencia1/aire"] = true;
  CHECK_EQ(run(24 * H + 10 * H + 2), std::string("fase"));                         // el aire está prendido
  phase_name = "vege";
  CHECK_EQ(run(24 * H + 10 * H + 3), std::string(""));                              // otra fase
}

TEST_CASE("reglas: cada N minutos tolera la vuelta de millis (T22)") {
  RulesEngine engine;
  Trigger every;
  every.kind = TriggerKind::INTERVAL;
  every.every_ms = 30U * 60U * 1000U;
  engine.set_rules({rule("r", every, {})});
  RuleContext ctx;
  uint32_t ms = 0xFFFFFFFFU - 45U * 60U * 1000U;  // 45 min antes de la vuelta
  int fired = 0;
  for (int second = 0; second <= 2 * 3600; second++) {
    ctx.now_ms = ms + static_cast<uint32_t>(second) * 1000U;
    fired += static_cast<int>(engine.evaluate(ctx).size());
  }
  CHECK_EQ(fired, 4);  // 30, 60, 90 y 120 min
}

TEST_CASE("reglas: un equipo cambia de estado") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::DEVICE;
  t.output = "potencia1/aire";
  t.state_on = true;
  c.rules = {rule("aire-on", t, {notify("prendió el aire")})};
  sim.room.configure(c);
  // Se cuentan los disparos en el log (el aviso tiene anti-repetición y taparía un disparo de más).
  auto fired = [&sim]() {
    int n = 0;
    for (const auto &rec : sim.log.records)
      n += rec.kind == LogKind::EVENT && rec.id == "aviso" && rec.cause == "regla:aire-on";
    return n;
  };
  sim.s = 10 * H;
  sim.room.on_device_state("potencia1/aire", true, sim.wall(), sim.ms());  // primer dato: no es un cambio
  sim.start_at(10 * H);
  sim.run_until(10 * H + 5);
  CHECK_EQ(fired(), 0);
  const bool states[] = {false, true, false, true, false};
  for (bool on : states) {
    sim.room.on_device_state("potencia1/aire", on, sim.wall(), sim.ms());
    sim.run_until(sim.s + 5);
  }
  CHECK_EQ(fired(), 2);  // sólo los dos pasajes a prendido
}

TEST_CASE("reglas: activar o desactivar otra regla") {
  Sim sim;
  RoomConfig c;
  Trigger every;
  every.kind = TriggerKind::INTERVAL;
  every.every_ms = 60000;
  Trigger at10;
  at10.kind = TriggerKind::TIME_OF_DAY;
  at10.minute_of_day = 10 * 60;
  Action disable;
  disable.kind = ActionKind::ENABLE_RULE;
  disable.rule = "cada-minuto";
  disable.on = false;
  Rule minute = rule("cada-minuto", every, {switch_action("potencia1/ventilador", true)});
  c.rules = {minute, rule("apagar-la-otra", at10, {disable})};
  sim.room.configure(c);
  sim.start_at(9 * H + 55 * M);
  sim.run_until(10 * H + 10 * M);
  CHECK(!sim.room.rules().find("cada-minuto")->enabled);
  // La orden puntual se repite cada minuto hasta las 10:00 y después no más.
  int after = 0;
  for (const auto &rec : sim.log.records)
    after += rec.kind == LogKind::ACTION && rec.id == "potencia1/ventilador" && rec.ms / 1000U > 10 * H;
  CHECK_EQ(after, 0);
}

TEST_CASE("reglas: lo que una regla apagó en otra sobrevive a guardar la config, y lo que elige el usuario le gana") {
  RulesEngine engine;
  Trigger every;
  every.kind = TriggerKind::INTERVAL;
  every.every_ms = 60000;
  const std::vector<Rule> saved = {rule("a", every, {}), rule("b", every, {})};
  engine.set_rules(saved);
  CHECK(engine.set_enabled("a", false));
  engine.set_rules(saved);  // cualquier guardado reaplica las reglas
  CHECK(!engine.find("a")->enabled);
  CHECK(engine.find("b")->enabled);
  CHECK_EQ(engine.switched().size(), 1U);
  // Desarmada porque falta una salida: al volver sigue como la dejó la otra regla.
  auto broken = saved;
  broken[0].enabled = false;
  engine.set_rules(broken, {"a"});
  engine.set_rules(saved);
  CHECK(!engine.find("a")->enabled);
  engine.release_enabled("a");
  CHECK(engine.find("a")->enabled);
  // El usuario la pausa y la vuelve a activar: queda como la dejó él.
  CHECK(engine.set_enabled("a", false));
  auto paused = saved;
  paused[0].enabled = false;
  engine.set_rules(paused);
  engine.set_rules(saved);
  CHECK(engine.find("a")->enabled);
  CHECK(engine.switched().empty());
}

TEST_CASE("reglas: al vencer la duración de una regla, la salida vuelve al controlador en el mismo tick") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  Trigger at = Trigger{};
  at.kind = TriggerKind::TIME_OF_DAY;
  at.minute_of_day = 12 * 60;
  c.rules = {rule("pausa", at, {switch_action("potencia1/deshumidificador", false, 10U * 60U * 1000U)})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 70.0f, s.ms()); };
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 20 * M);

  CHECK_EQ(sim.when("potencia1/deshumidificador", true), 11 * H + 59 * M);
  CHECK_EQ(sim.cause_of("potencia1/deshumidificador", true), std::string("controlador:hr (demand)"));
  CHECK_EQ(sim.when("potencia1/deshumidificador", false), 12 * H);
  CHECK_EQ(sim.cause_of("potencia1/deshumidificador", false), std::string("regla:pausa"));
  CHECK_EQ(sim.when("potencia1/deshumidificador", true, 1), 12 * H + 10 * M);
  CHECK_EQ(sim.cause_of("potencia1/deshumidificador", true, 1), std::string("controlador:hr (demand)"));
}

TEST_CASE("reglas: una orden puntual no se impone a un controlador; sobre una salida libre sí") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  Trigger at = Trigger{};
  at.kind = TriggerKind::TIME_OF_DAY;
  at.minute_of_day = 12 * 60;
  c.rules = {rule("puntual", at, {switch_action("potencia1/deshumidificador", true), switch_action("potencia1/luz-aux", true)})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 58.0f, s.ms()); };  // en banda: deshumidificador apagado
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 5 * M);
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), -1);
  CHECK_EQ(sim.when("potencia1/luz-aux", true), 12 * H);
}

TEST_CASE("reglas: cambiar el objetivo de un controlador aplica a la fase activa") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};  // vege 60/60
  Trigger at = Trigger{};
  at.kind = TriggerKind::TIME_OF_DAY;
  at.minute_of_day = 12 * 60;
  Action set;
  set.kind = ActionKind::SET_TARGET;
  set.controller = "hr";
  set.day = 50.0f;  // la noche no cambia
  c.rules = {rule("bajar-hr", at, {set})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 58.0f, s.ms()); };
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 1);
  CHECK_NEAR(sim.room.controller_steps()[0].target, 50.0, 1e-6);  // de día (luces 06-24)
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), 12 * H);  // mismo tick: 58 >= 50 + 5
  const auto &targets = sim.room.controllers()[0].config().targets;
  CHECK_EQ(targets.size(), 1U);
  CHECK_NEAR(targets[0].target.night, 60.0, 1e-6);
}

TEST_CASE("reglas: el objetivo de una regla sobrevive a un guardado") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};  // vege 60/60
  Trigger at = Trigger{};
  at.kind = TriggerKind::TIME_OF_DAY;
  at.minute_of_day = 12 * 60;
  Action set;
  set.kind = ActionKind::SET_TARGET;
  set.controller = "hr";
  set.day = 50.0f;  // la noche no cambia
  c.rules = {rule("bajar-hr", at, {set})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 58.0f, s.ms()); };
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 1);
  CHECK_NEAR(sim.room.controller_steps()[0].target, 50.0, 1e-6);
  // Guardar otra sección: apply_room_config_ rehace la config desde lo guardado (60) y la regla sigue vigente.
  sim.room.configure(c);
  CHECK_NEAR(sim.room.controllers()[0].config().targets[0].target.day, 50.0, 1e-6);
  sim.run_until(12 * H + 2);
  CHECK_NEAR(sim.room.controller_steps()[0].target, 50.0, 1e-6);
}

TEST_CASE("reglas: el objetivo de una regla se pierde al cambiar la fase activa") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};  // vege 60/60
  Trigger at = Trigger{};
  at.kind = TriggerKind::TIME_OF_DAY;
  at.minute_of_day = 12 * 60;
  Action set;
  set.kind = ActionKind::SET_TARGET;
  set.controller = "hr";
  set.day = 50.0f;  // la noche no cambia
  c.rules = {rule("bajar-hr", at, {set})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 58.0f, s.ms()); };
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 1);
  CHECK_NEAR(sim.room.controllers()[0].config().targets[0].target.day, 50.0, 1e-6);
  CHECK(sim.room.set_phase("secado", sim.wall(), sim.ms()));
  CHECK(sim.room.set_phase("vege", sim.wall(), sim.ms()));
  // Volver a vege: el objetivo es el guardado (60), no el de la regla de antes.
  CHECK_NEAR(sim.room.controllers()[0].config().targets[0].target.day, 60.0, 1e-6);
}

TEST_CASE("reglas: SET_TARGET de VPD sin objetivo previo toma la noche de la fase") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  ControllerConfig v;
  v.id = "vpd";
  v.variable = Variable::VPD;
  v.source = {SourceOp::SINGLE, {"clima1"}};
  v.band = 0.1f;
  v.outputs = {{"deshumidificador", Direction::RAISES}};
  c.controllers = {v};  // sin objetivos propios: rige la fase
  Trigger at = Trigger{};
  at.kind = TriggerKind::TIME_OF_DAY;
  at.minute_of_day = 12 * 60;
  Action set;
  set.kind = ActionKind::SET_TARGET;
  set.controller = "vpd";
  set.day = 1.3f;  // solo el día: la noche tiene que salir de la fase activa (vege)
  c.rules = {rule("vpd-dia", at, {set})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) {
    s.room.on_sensor("clima1/temp", 25.0f, s.ms());
    s.room.on_sensor("clima1/rh", 60.0f, s.ms());
  };
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 1);
  const auto &targets = sim.room.controllers()[0].config().targets;
  CHECK_EQ(targets.size(), 1U);
  CHECK_NEAR(targets[0].target.day, 1.3, 1e-6);
  const Phase *vege = sim.room.phases().find("vege");
  CHECK(vege != nullptr);
  CHECK(vege != nullptr && std::isfinite(vege->night.vpd_kpa));
  CHECK(std::isnan(targets[0].target.night));
  // 02:00 del día siguiente: vege de noche (luces 06-24). El controlador tiene objetivo y está gobernando.
  sim.run_until(26 * H);
  CHECK_NEAR(sim.room.controller_steps()[0].target, vege->night.vpd_kpa, 1e-6);
  CHECK(sim.room.controller_steps()[0].active);
  CHECK(sim.room.controller_steps()[0].why != ControllerWhy::NO_TARGET);
}

TEST_CASE("controlador en la sala: fuente vencida apaga la salida y avisa") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  sim.room.configure(c);
  bool feeding = true;
  sim.each_second = [&feeding](Sim &s) {
    if (feeding)
      s.room.on_sensor("clima1/rh", 80.0f, s.ms());
  };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 10);
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), 10 * H);
  feeding = false;  // el sensor deja de informar a las 10:00:10
  sim.run_until(10 * H + 10 + 181);
  CHECK_EQ(sim.when("potencia1/deshumidificador", false), -1);
  const int64_t off_at = 10 * H + 10 + 181 + kDefaultControllerNoDataGraceMs / 1000;
  sim.run_until(off_at);
  CHECK_EQ(sim.when("potencia1/deshumidificador", false), off_at);
  CHECK_EQ(sim.cause_of("potencia1/deshumidificador", false), std::string("controlador:hr (no_data)"));
  int no_data = 0;
  for (const auto &text : sim.notifier.texts)
    no_data += text.find("sin dato válido") != std::string::npos;
  CHECK_EQ(no_data, 1);
}

TEST_CASE("cada acción queda con su causa") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  c.rules = {rule("pre-luz", light_trigger(true, -60), {switch_action("potencia1/luz2", true, 2U * 60U * 1000U)})};
  Action dim;
  dim.kind = ActionKind::DIM;
  dim.output = "potencia1/dim";
  dim.level_pct = 40.0f;
  dim.ramp_ms = 15U * 60U * 1000U;
  c.rules.push_back(rule("amanecer", light_trigger(true, 0), {dim}));
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 70.0f, s.ms()); };
  sim.start_at(4 * H + 50 * M);
  sim.room.manual("potencia1/extractor", true, sim.ms(), 60000);
  sim.run_until(6 * H + 5 * M);

  int actions = 0;
  for (const auto &rec : sim.log.records) {
    if (rec.kind != LogKind::ACTION)
      continue;
    actions++;
    CHECK(!rec.cause.empty());
  }
  for (const auto &cmd : sim.io.sent)
    CHECK(!cmd.cause.empty());
  CHECK(actions >= 6);
  CHECK_EQ(sim.cause_of("potencia1/extractor", true), std::string("manual"));
  CHECK_EQ(sim.cause_of("potencia1/luz2", true), std::string("regla:pre-luz"));
  CHECK_EQ(sim.cause_of("potencia1/deshumidificador", true), std::string("controlador:hr (demand)"));
  bool dim_logged = false;
  for (const auto &rec : sim.log.records)
    dim_logged = dim_logged || (rec.id == "potencia1/dim" && rec.cause == "regla:amanecer");
  CHECK(dim_logged);
}

TEST_CASE("avisos: {hora} y {clave} se reemplazan con coma decimal y unidad") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60 + 30;
  c.rules = {rule("aviso", t, {notify("A las {hora}: {clima1/temp}, {clima1/rh}, {clima1/vpd}, {co2a/co2}, {luz1/lux}.")})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) {
    s.room.on_sensor("clima1/temp", 24.5f, s.ms());
    s.room.on_sensor("clima1/rh", 55.0f, s.ms());
    s.room.on_sensor("co2a/co2", 812.4f, s.ms());
    s.room.on_sensor("luz1/lux", 40000.0f, s.ms());
  };
  sim.start_at(8 * H);
  sim.run_until(8 * H + 40 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
  if (sim.notifier.texts.size() != 1U) return;
  const std::string &text = sim.notifier.texts[0];
  CHECK(text.rfind("A las 08:30: 24,5 °C, 55 %, 1,", 0) == 0);  // VPD de 24,5 °C y 55 %: 1,3x kPa
  CHECK(text.find(" kPa, 812 ppm, 40000 lx.") != std::string::npos);
  CHECK(text.find('.') == text.size() - 1);  // ningún punto decimal: sólo el del final
}

TEST_CASE("avisos: sin dato, vencido o con clave desconocida dicen —, y sin hora {hora} también") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::SENSOR;
  t.key = "clima1/rh";
  t.compare = Compare::ABOVE;
  t.value = 70.0f;
  c.rules = {rule("aviso", t, {notify("{hora} {clima1/temp} {nada/temp} {sin cerrar {}")})};
  sim.room.configure(c);
  sim.time_valid = false;
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", s.s < 9 * H + 60 ? 50.0f : 80.0f, s.ms()); };
  sim.start_at(9 * H);
  sim.run_until(9 * H + 5 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
  if (sim.notifier.texts.size() != 1U) return;
  CHECK_EQ(sim.notifier.texts[0], std::string("— — — {sin cerrar {}"));
}

TEST_CASE("avisos: el anti-repetición cuenta el texto escrito, no el valor: dentro de 10 min sale 'silenciado'") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::INTERVAL;
  t.every_ms = 60000;
  c.rules = {rule("aviso", t, {notify("Hace calor: {clima1/temp}")})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/temp", 30.0f + static_cast<float>(s.s % 7), s.ms()); };
  sim.start_at(9 * H);
  sim.run_until(9 * H + 5 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
  if (sim.notifier.texts.size() != 1U) return;
  CHECK(sim.notifier.texts[0].rfind("Hace calor: 3", 0) == 0);
  int silenciados = 0;
  for (const auto &rec : sim.log.records)
    if (rec.id == "aviso" && rec.value.find("(silenciado)") != std::string::npos) silenciados++;
  CHECK(silenciados >= 3);
}

TEST_CASE("regla SWITCH ON a CO2: sin plazo o con mas de 5 min se ignora; 5 min se ejecuta; OFF no cambia") {
  struct Caso { uint32_t duration_ms; bool on; int ejecuta; };
  const Caso casos[] = {{0U, true, 0}, {6U * 60U * 1000U, true, 0}, {5U * 60U * 1000U, true, 1}, {0U, false, 1}};
  for (const Caso &caso : casos) {
    Sim sim;
    RoomConfig c;
    c.roles["co2_valvula"] = {"p/co2"};
    c.roles["extractor"] = {"p/extractor"};  // extractor apagado: el ON de CO2 pasa gas_safe_
    c.light_mode = LightMode::SENSOR;  // luz por sensor (como test_manual_extend)
    c.light_sensor_key = "p/lux";
    Trigger t;
    t.kind = TriggerKind::TIME_OF_DAY;
    t.minute_of_day = 10 * 60 + 1;
    c.rules = {rule("gas", t, {switch_action("p/co2", caso.on, caso.duration_ms)})};
    sim.each_second = [](Sim &s) { s.room.on_device_state("p/extractor", false, s.wall(), s.ms()); s.room.on_sensor("p/lux", 2000, s.ms());
      s.room.on_sensor("clima/co2", 800, s.ms()); };  // sin lectura de CO2 el gas no abre
    sim.room.configure(c);
    sim.start_at(10 * H);
    sim.run_until(10 * H + 2 * M);
    int sent = 0;
    for (const auto &cmd : sim.io.sent)
      if (cmd.output == "p/co2" && cmd.kind == cp::CommandKind::SWITCH && cmd.on == caso.on) ++sent;
    CHECK_EQ(sent, caso.ejecuta);
    bool ignorada = false;
    for (const auto &rec : sim.log.records)
      if (rec.kind == cp::LogKind::EVENT && rec.id == "p/co2" && rec.cause == "regla:gas" &&
          rec.value == "regla ignorada: CO2 sin plazo o más de 5 min")
        ignorada = true;
    CHECK_EQ(ignorada, caso.ejecuta == 0);
  }
}

TEST_CASE("condicion de dia del ciclo o de la fase: rangos, dia 1 = inicio, dia desconocido no cumple") {
  // Una regla que dispara cada segundo con una sola condición de día: cuántas veces dispara en el segundo tick.
  auto fires = [](DaySource source, int32_t from, int32_t to, int32_t cycle_day, int32_t phase_day) {
    Rule rule;
    rule.id = "dia";
    rule.trigger.kind = TriggerKind::INTERVAL;
    rule.trigger.every_ms = 1000;
    Condition c;
    c.kind = ConditionKind::DAY;
    c.day_of = source;
    c.day_from = from;
    c.day_to = to;
    rule.conditions.push_back(c);
    RulesEngine engine;
    engine.set_rules({rule});
    RuleContext ctx;
    ctx.cycle_day = cycle_day;
    ctx.phase_day = phase_day;
    engine.evaluate(ctx);  // primera lectura: fija la base del intervalo
    ctx.now_ms = 1000;
    return engine.evaluate(ctx).size();
  };
  CHECK_EQ(fires(DaySource::CYCLE, 5, 10, 5, 0), 1U);   // desde 5 hasta 10: el día 5 entra
  CHECK_EQ(fires(DaySource::CYCLE, 5, 10, 4, 0), 0U);
  CHECK_EQ(fires(DaySource::CYCLE, 5, 10, 10, 0), 1U);  // el último día entra
  CHECK_EQ(fires(DaySource::CYCLE, 5, 10, 11, 0), 0U);
  CHECK_EQ(fires(DaySource::CYCLE, 5, 0, 500, 0), 1U);  // sólo desde 5, sin fin
  CHECK_EQ(fires(DaySource::CYCLE, 0, 7, 7, 0), 1U);    // sólo hasta 7, sin inicio
  CHECK_EQ(fires(DaySource::CYCLE, 0, 7, 8, 0), 0U);
  CHECK_EQ(fires(DaySource::PHASE, 3, 3, 0, 3), 1U);    // la cuenta de fase no mira el día del ciclo
  CHECK_EQ(fires(DaySource::PHASE, 3, 3, 3, 0), 0U);
  CHECK_EQ(fires(DaySource::CYCLE, 1, 999, 0, 0), 0U);  // sin ciclo registrado no se cumple
  CHECK_EQ(fires(DaySource::PHASE, 1, 0, 5, 0), 0U);    // sin fecha de la fase no se cumple
}

TEST_CASE("dia del ciclo en la sala: dia 1 = inicio del ciclo; sin ciclo registrado no se cumple") {
  // Cada hora, sólo en el día 3 del ciclo: de 13:00 a 23:00 son 11 disparos. Sin ciclo registrado, ninguno.
  const auto disparos_en_dia_3 = [](bool con_ciclo) {
    Sim sim;
    RoomConfig c;
    Condition dia;
    dia.kind = ConditionKind::DAY;
    dia.day_of = DaySource::CYCLE;
    dia.day_from = 3;
    dia.day_to = 3;
    Trigger cada_hora;
    cada_hora.kind = TriggerKind::INTERVAL;
    cada_hora.every_ms = 3600U * 1000U;
    c.rules = {rule("ciclo3", cada_hora, {switch_action("potencia1/extractor", true)}, {dia})};
    sim.room.configure(c);
    // Día 0 del simulador es 1970-01-01: se arranca en el día 5 para que la fecha del ciclo (día 3) sea válida.
    sim.start_at(5 * 24 * H + 12 * H);
    if (con_ciclo)
      sim.room.phases().add_cycle_entry(CycleEntry{"vege", phase_date(sim.wall().day - 2)});  // hoy es el día 3
    sim.run_until(6 * 24 * H + 30 * M);
    size_t encendidos = 0;  // acciones ejecutadas: el registro de la sala, como Sim::when
    for (const auto &rec : sim.log.records)
      if (rec.kind == cp::LogKind::ACTION && rec.id == "potencia1/extractor" && rec.value == "on")
        encendidos++;
    return encendidos;
  };
  CHECK_EQ(disparos_en_dia_3(true), 11U);
  CHECK_EQ(disparos_en_dia_3(false), 0U);
}

TEST_CASE("de punta a punta en la sala: la regla de día del ciclo dispara ese día, no el anterior ni el siguiente") {
  Sim sim;
  RoomConfig c;
  Condition dia;
  dia.kind = ConditionKind::DAY;
  dia.day_of = DaySource::CYCLE;
  dia.day_from = 3;
  dia.day_to = 3;
  Trigger cada_hora;
  cada_hora.kind = TriggerKind::INTERVAL;
  cada_hora.every_ms = 3600U * 1000U;
  c.rules = {rule("ciclo3", cada_hora, {switch_action("potencia1/extractor", true)}, {dia})};
  sim.room.configure(c);
  // El ciclo empezó el día 3 del simulador: el día 3 del ciclo es el día 5, el día 2 es el día 4.
  sim.room.phases().add_cycle_entry(CycleEntry{"vege", phase_date(3)});
  const auto encendidos = [&sim]() {
    size_t n = 0;
    for (const auto &rec : sim.log.records)
      if (rec.kind == cp::LogKind::ACTION && rec.id == "potencia1/extractor" && rec.value == "on")
        n++;
    return n;
  };
  sim.start_at(4 * 24 * H + 12 * H);
  sim.run_until(4 * 24 * H + 23 * H + 59 * M);  // día 2 del ciclo: no dispara
  CHECK_EQ(encendidos(), 0U);
  sim.run_until(5 * 24 * H + 23 * H + 59 * M);  // día 3 del ciclo: una vez por hora, de 0:00 a 23:00
  CHECK_EQ(encendidos(), 24U);
  sim.run_until(6 * 24 * H + 23 * H + 59 * M);  // día 4 del ciclo: no dispara
  CHECK_EQ(encendidos(), 24U);
}

// La regla editada a una hora que todavía no pasó puede disparar ese día. Hoy hereda la marca de la hora vieja.
TEST_CASE("regla editada a una hora que todavia no paso dispara ese dia") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("riego", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.start_at(7 * H + 55 * M);
  sim.run_until(8 * H + 10 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);

  Trigger tarde;
  tarde.kind = TriggerKind::TIME_OF_DAY;
  tarde.minute_of_day = 18 * 60;
  c.rules = {rule("riego", tarde, {notify("riego 18")})};
  sim.room.configure(c);
  sim.run_until(18 * H + 1 * M);
  CHECK_EQ(sim.notifier.texts.size(), 2U);
  if (sim.notifier.texts.size() == 2U) CHECK_EQ(sim.notifier.texts[1], std::string("riego 18"));
}

// Una regla nueva a una hora futura de hoy dispara; no hereda marca de nadie.
TEST_CASE("regla nueva a una hora futura de hoy dispara") {
  Sim sim;
  RoomConfig c;
  sim.room.configure(c);
  sim.start_at(8 * H);
  sim.run_until(8 * H + 10 * M);
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 9 * 60;
  c.rules = {rule("nueva", t, {notify("nueva 9")})};
  sim.room.configure(c);
  sim.run_until(9 * H + 1 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

// El reloj que vuelve atrás y se adelanta de nuevo no dispara otra vez la regla que ya corrió hoy.
TEST_CASE("reloj que vuelve atras no dispara dos veces el mismo dia") {
  Sim sim;
  RoomConfig c;
  Trigger t;
  t.kind = TriggerKind::TIME_OF_DAY;
  t.minute_of_day = 8 * 60;
  c.rules = {rule("0800", t, {notify("riego 8")})};
  sim.room.configure(c);
  sim.start_at(7 * H + 55 * M);
  sim.run_until(8 * H + 5 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
  sim.start_at(7 * H + 50 * M);  // el reloj vuelve 15 min
  sim.run_until(8 * H + 5 * M);
  CHECK_EQ(sim.notifier.texts.size(), 1U);
}

// Caso real 2026-11-05: una sola lámpara con DIM. A la noche el master apaga el dim, las otras siguen prendidas, los
// sensores ven luz y «Fuga de luz» corta la alimentación. A la mañana siguiente la alimentación tiene que volver.
TEST_CASE("reglas: fuga de luz al apagar + 2 min corta la alimentación y a la mañana las lámparas vuelven") {
  Sim sim;
  RoomConfig c;
  c.light_power_key = "cp-potencia/lamparas";
  c.light_power_watched = true;  // el luxímetro de la regla: de noche la alimentación no se corta por horario
  c.output_sources[c.light_power_key] = {"cp-potencia", "switch/Lamparas"};
  c.output_sources["cp-potencia/luces_dim"] = {"cp-potencia", "light/Luces dim"};
  c.roles["luz"] = {"cp-potencia/luces_dim"};
  c.dimmable_outputs.insert("cp-potencia/luces_dim");
  // Cuando se apagan las luces + 2 min (pasada la rampa), si todavía hay luz: corta la alimentación.
  Condition lux_alto;
  lux_alto.kind = ConditionKind::SENSOR;
  lux_alto.key = "clima1/lux";
  lux_alto.compare = Compare::ABOVE;
  lux_alto.value = 1000.0f;
  c.rules = {rule("fuga-de-luz", light_trigger(false, 2), {switch_action(c.light_power_key, false), notify("Fuga de luz")},
                  {lux_alto}),
             rule("lamparas-al-prender", light_trigger(true, 0), {switch_action(c.light_power_key, true)})};
  sim.room.configure(c);
  sim.room.set_light_ramp_s(60);
  // Tres lámparas sin DIM: con la alimentación prendida hay luz aunque el dim esté apagado.
  sim.each_second = [&c](Sim &s) {
    const auto p = s.io.to(c.light_power_key);
    s.room.on_sensor("clima1/lux", !p.empty() && p.back().on ? 5000.0f : 0.0f, s.ms());
  };
  sim.start_at(10 * H);
  sim.run_until(23 * H + 59 * M);
  CHECK_EQ(sim.when(c.light_power_key, false), -1);
  sim.run_until(24 * H + 30 * M);
  CHECK(sim.when(c.light_power_key, false) > 24 * H);
  CHECK_EQ(sim.cause_of(c.light_power_key, false), std::string("regla:fuga-de-luz"));
  sim.run_until(24 * H + 7 * H);
  const auto p = sim.io.to(c.light_power_key);
  CHECK(!p.empty() && p.back().on);
}

// Caso real 2026-11-10: a las 00:02 Clima 1 estaba caído, la condición de lux no se cumplió y «Fuga de luz» (luces
// apagadas + 2 min) no volvió a mirar: las lámparas quedaron prendidas hasta que alguien las cortó a mano.
// Arreglo de configuración: un virtual MAX con todos los luxímetros (alcanza con uno vivo que vea luz) y una regla
// que mira cada minuto mientras las luces estén apagadas.
namespace {
struct FugaCaso {
  RoomConfig c;
  explicit FugaCaso(bool nueva) {
    c.light_power_key = "cp-potencia/lamparas";
    c.light_power_watched = true;  // los luxímetros de la regla
    c.output_sources[c.light_power_key] = {"cp-potencia", "switch/Lamparas"};
    c.output_sources["cp-potencia/luces_dim"] = {"cp-potencia", "light/Luces dim"};
    c.roles["luz"] = {"cp-potencia/luces_dim"};
    c.dimmable_outputs.insert("cp-potencia/luces_dim");
    Condition lux_alto;
    lux_alto.kind = ConditionKind::SENSOR;
    lux_alto.compare = Compare::ABOVE;
    lux_alto.value = 1000.0f;
    Rule fuga;
    if (nueva) {
      c.virtuals = {VirtualSensor{"luz-max", {SourceOp::MAX, {"clima1/bh1750_5c", "clima2/bh1750_23", "clima3/bh1750_23"}}, false, "luz-max"}};
      lux_alto.key = "luz-max/lux";
      Condition apagadas;
      apagadas.kind = ConditionKind::LIGHTS;
      apagadas.on = false;
      Trigger cada_minuto;
      cada_minuto.kind = TriggerKind::INTERVAL;
      cada_minuto.every_ms = 60U * 1000U;
      fuga = rule("fuga-de-luz", cada_minuto, {switch_action(c.light_power_key, false)}, {apagadas, lux_alto});
    } else {
      lux_alto.key = "clima1/bh1750_5c/lux";
      fuga = rule("fuga-de-luz", light_trigger(false, 2), {switch_action(c.light_power_key, false)}, {lux_alto});
    }
    c.rules = {fuga, rule("lamparas-al-prender", light_trigger(true, 0), {switch_action(c.light_power_key, true)})};
  }
};

// Clima 1 y Clima 2 se caen a las 23:45; sólo Clima 2 vuelve, a las 00:15. Lámparas sin DIM: con alimentación hay luz.
void fuga_noche(Sim &sim, const RoomConfig &c) {
  sim.room.configure(c);
  sim.room.set_light_ramp_s(60);
  sim.each_second = [&c](Sim &s) {
    const auto p = s.io.to(c.light_power_key);
    const bool luz = !p.empty() && p.back().on;
    const int64_t hoy = s.s % (24 * H);
    const bool clima2_vivo = s.s < 23 * H + 45 * M || (s.s >= 24 * H && hoy >= 15 * M);
    if (clima2_vivo) s.room.on_sensor("clima2/bh1750_23/lux", luz ? 25000.0f : 0.0f, s.ms());
    if (s.s < 23 * H + 45 * M) s.room.on_sensor("clima1/bh1750_5c/lux", luz ? 1100.0f : 0.0f, s.ms());
  };
  sim.start_at(10 * H);
}
}  // namespace

TEST_CASE("reglas: fuga de luz con un solo sensor y un solo vistazo no corta si el sensor falta a las 00:02") {
  Sim sim;
  FugaCaso k(false);
  fuga_noche(sim, k.c);
  sim.run_until(24 * H + 60 * M);
  CHECK_EQ(sim.when(k.c.light_power_key, false), -1);
}

TEST_CASE("reglas: fuga de luz con el máximo de todos los luxímetros, cada minuto, corta cuando vuelve un sensor") {
  Sim sim;
  FugaCaso k(true);
  fuga_noche(sim, k.c);
  sim.run_until(23 * H + 59 * M);
  CHECK_EQ(sim.when(k.c.light_power_key, false), -1);  // de día no corta aunque haya luz
  sim.run_until(24 * H + 60 * M);
  const int64_t corte = sim.when(k.c.light_power_key, false);
  CHECK(corte >= 24 * H + 15 * M && corte <= 24 * H + 17 * M);
  CHECK_EQ(sim.cause_of(k.c.light_power_key, false), std::string("regla:fuga-de-luz"));
  sim.run_until(24 * H + 7 * H);
  const auto p = sim.io.to(k.c.light_power_key);
  CHECK(!p.empty() && p.back().on);  // a la mañana vuelve
}
