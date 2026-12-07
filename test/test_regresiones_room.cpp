// Regresiones de Room: cada test reproduce, con la API pública, un defecto ya corregido.
#include <cmath>

#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

ControllerConfig hygrostat(const std::string &id = "hr") {
  ControllerConfig c;
  c.id = id;
  c.variable = Variable::RH;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {60.0f, 60.0f}}};
  c.band = 5.0f;
  c.outputs = {{"deshumidificador", Direction::LOWERS}};
  return c;
}

Rule at_time(const std::string &id, int32_t minute, std::vector<Action> actions) {
  Rule r;
  r.id = id;
  r.trigger.kind = TriggerKind::TIME_OF_DAY;
  r.trigger.minute_of_day = minute;
  r.actions = std::move(actions);
  return r;
}

Action set_output(const std::string &output, bool on, uint32_t duration_ms = 0) {
  Action a;
  a.kind = ActionKind::SWITCH;
  a.output = output;
  a.on = on;
  a.duration_ms = duration_ms;
  return a;
}

int count_commands(const Sim &sim, const std::string &output, bool on) {
  int n = 0;
  for (const auto &c : sim.io.sent)
    n += c.output == output && c.kind == CommandKind::SWITCH && c.on == on;
  return n;
}

}  // namespace

TEST_CASE("config nueva a mitad de riego: la bomba se apaga a los M min y la válvula cierra") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  sim.room.irrigate_manual(1, 5 * 60 * 1000);
  sim.run_until(10 * H + 60);
  sim.room.configure(cptest::irrigation_room());  // se guarda la config mientras riega
  sim.run_until(10 * H + 10 * M);
  CHECK_EQ(sim.when("riego1/bomba", false), 10 * H + 2 + 5 * M);
  CHECK_EQ(sim.when("riego1/zona1", false), 10 * H + 3 + 5 * M);
}

TEST_CASE("un controlador que se saca de la config apaga su salida") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 80.0f, s.ms()); };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 10);
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), 10 * H);
  c.controllers.clear();
  sim.room.configure(c);
  sim.run_until(10 * H + 20);
  CHECK_EQ(sim.when("potencia1/deshumidificador", false), 10 * H + 11);
}

TEST_CASE("ventilación que se muda de salida: la salida vieja se apaga en el tick siguiente, no dentro de configure") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"ventilador", {"vent1/salida8"}}};
  sim.room.configure(c);
  sim.start_at(10 * H);
  CHECK_EQ(sim.when("vent1/salida8", true), 10 * H);
  c.roles = {{"ventilador", {"vent1/salida12"}}};
  sim.room.configure(c);
  CHECK_EQ(count_commands(sim, "vent1/salida8", false), 0);
  sim.run_until(10 * H + 1);
  CHECK_EQ(sim.when("vent1/salida8", false), 10 * H + 1);
  CHECK_EQ(sim.cause_of("vent1/salida8", false), std::string("fin de ventilación"));
}

TEST_CASE("un controlador que pierde el rol de su salida la apaga aunque la salida tenga apagar_sin_dueno=false") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  c.sin_apagado_sin_dueno = {"potencia1/deshumidificador"};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 80.0f, s.ms()); };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 10);
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), 10 * H);
  c.roles.clear();
  sim.room.configure(c);
  CHECK_EQ(count_commands(sim, "potencia1/deshumidificador", false), 0);
  sim.run_until(10 * H + 20);
  CHECK_EQ(sim.when("potencia1/deshumidificador", false), 10 * H + 11);
}

TEST_CASE("salida ON sin dueño con apagar_sin_dueno=false, que el master nunca mandó ON: no se apaga") {
  Sim sim;
  RoomConfig c;
  c.sin_apagado_sin_dueno = {"potencia1/lamparas"};
  sim.room.configure(c);
  sim.start_at(10 * H);
  sim.room.on_device_state("potencia1/lamparas", true, sim.wall(), sim.ms());
  sim.run_until(10 * H + 30);
  CHECK_EQ(count_commands(sim, "potencia1/lamparas", false), 0);

  // Control: sin la marca, la misma salida sí se apaga en el tick siguiente.
  Sim control;
  RoomConfig sin_marca;
  control.room.configure(sin_marca);
  control.start_at(10 * H);
  control.room.on_device_state("potencia1/lamparas", true, control.wall(), control.ms());
  control.run_until(10 * H + 30);
  CHECK_EQ(control.when("potencia1/lamparas", false), 10 * H + 1);
}

TEST_CASE("ventilación con un manual ON vigente no se apaga al mudarse; al soltarlo, se apaga en el tick siguiente") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"ventilador", {"vent1/salida8"}}};
  sim.room.configure(c);
  sim.start_at(10 * H);
  sim.room.manual("vent1/salida8", true, sim.ms());
  c.roles = {{"ventilador", {"vent1/salida12"}}};
  sim.room.configure(c);
  sim.run_until(10 * H + 60);
  CHECK_EQ(sim.when("vent1/salida8", false), -1);
  sim.room.manual_release("vent1/salida8");
  sim.run_until(10 * H + 61);
  CHECK_EQ(sim.when("vent1/salida8", false), 10 * H + 61);
}

TEST_CASE("ventilación con una regla de duración ON vigente no se apaga al mudarse; al vencer la regla, se apaga") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"ventilador", {"vent1/salida8"}}};
  c.rules = {at_time("ventilar", 10 * 60, {set_output("vent1/salida8", true, 300U * 1000U)})};
  sim.room.configure(c);
  sim.start_at(10 * H - 60);
  sim.run_until(10 * H + 10);
  c.roles = {{"ventilador", {"vent1/salida12"}}};
  sim.room.configure(c);
  sim.run_until(10 * H + 299);
  CHECK_EQ(sim.when("vent1/salida8", false), -1);
  sim.run_until(10 * H + 301);
  CHECK_EQ(sim.when("vent1/salida8", false), 10 * H + 300);
}

TEST_CASE("un controlador sin objetivo no le suelta la salida a otro que la gobierna") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  ControllerConfig vpd;
  vpd.id = "vpd";
  vpd.variable = Variable::VPD;  // sin objetivo en vege: NO_TARGET
  vpd.source = {SourceOp::SINGLE, {"clima1"}};
  vpd.band = 0.1f;
  vpd.outputs = {{"deshumidificador", Direction::RAISES}};
  c.controllers = {hygrostat(), vpd};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 80.0f, s.ms()); };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 10);
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), 10 * H);
}

TEST_CASE("en modo horario el master manda las luces, también tras reiniciar a mitad del período") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"luz", {"potencia1/luces"}}};
  sim.room.configure(c);  // vege: 06:00-24:00
  sim.start_at(10 * H);    // el master arranca a mitad del período de luz
  sim.run_until(24 * H + 60);
  CHECK_EQ(sim.when("potencia1/luces", true), 10 * H);
  CHECK_EQ(sim.cause_of("potencia1/luces", true), std::string("luz:horario"));
  CHECK_EQ(sim.when("potencia1/luces", false), 24 * H);
}

TEST_CASE("dos reglas con duración sobre el mismo equipo: al vencer la segunda vuelve la primera") {
  Sim sim;
  RoomConfig c;
  c.rules = {at_time("ventilar", 12 * 60, {set_output("potencia1/extractor", true, 60U * 60U * 1000U)}),
             at_time("pausa", 12 * 60 + 10, {set_output("potencia1/extractor", false, 10U * 60U * 1000U)})};
  sim.room.configure(c);
  sim.start_at(11 * H + 59 * M);
  sim.run_until(13 * H + 5 * M);
  CHECK_EQ(sim.when("potencia1/extractor", true), 12 * H);
  CHECK_EQ(sim.when("potencia1/extractor", false), 12 * H + 10 * M);
  CHECK_EQ(sim.when("potencia1/extractor", true, 1), 12 * H + 20 * M);
  CHECK_EQ(sim.cause_of("potencia1/extractor", true, 1), std::string("regla:ventilar"));
  CHECK_EQ(sim.when("potencia1/extractor", false, 1), 13 * H);
}

TEST_CASE("una orden puntual ignorada no reaparece cuando el controlador suelta la salida") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  c.rules = {at_time("puntual", 12 * 60, {set_output("potencia1/deshumidificador", true)})};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 62.0f, s.ms()); };  // en banda: apagado
  sim.start_at(11 * H + 59 * M);
  sim.run_until(13 * H);
  c.controllers[0].enabled = false;  // un día se desactiva el controlador
  c.rules.clear();
  sim.room.configure(c);
  sim.run_until(13 * H + 5 * M);
  CHECK_EQ(count_commands(sim, "potencia1/deshumidificador", true), 0);
}

TEST_CASE("guardar la config no vuelve a disparar un riego por sensor, y arrancar seco tampoco") {
  Rule seco;
  seco.id = "seco";
  seco.trigger.kind = TriggerKind::SENSOR;
  seco.trigger.key = "maceta1/humedad";
  seco.trigger.compare = Compare::BELOW;
  seco.trigger.value = 30.0f;
  Action riego;
  riego.kind = ActionKind::SWITCH;
  riego.output = "riego1/zona2";
  riego.on = true;
  riego.duration_ms = 3U * 60U * 1000U;
  seco.actions = {riego};
  RoomConfig c = cptest::irrigation_room();
  c.rules = {seco};

  Sim sim;
  sim.room.configure(c);
  float moisture = 40.0f;
  sim.each_second = [&moisture](Sim &s) { s.room.on_sensor("maceta1/humedad", moisture, s.ms()); };
  sim.start_at(14 * H);
  sim.run_until(14 * H + 60);
  moisture = 25.0f;  // se seca: riega una vez
  sim.run_until(14 * H + 10 * M);
  sim.room.configure(c);  // el usuario guarda cualquier cambio
  sim.run_until(14 * H + 20 * M);
  CHECK(sim.when("riego1/zona2", true) >= 0);
  CHECK_EQ(sim.when("riego1/zona2", true, 1), -1);

  Sim boot;
  boot.room.configure(c);
  float dry = 25.0f;
  boot.each_second = [&dry](Sim &s) { s.room.on_sensor("maceta1/humedad", dry, s.ms()); };
  boot.start_at(9 * H);
  boot.run_until(9 * H + 10 * M);
  CHECK_EQ(boot.when("riego1/zona2", true), -1);
}

TEST_CASE("una muestra de flujo de antes de prender la bomba no cuenta como flujo") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(8 * H);
  sim.room.on_sensor("riego1/flujo", 1.0f, sim.ms());  // quedó una lectura vieja, todavía vigente
  sim.run_until(8 * H + 30);
  sim.room.irrigate_manual(1, 2 * 60 * 1000);
  sim.run_until(8 * H + 60);  // la bomba prendió a las 08:00:32 y no llegó ningún flujo nuevo
  int alerts = 0;
  for (const auto &t : sim.notifier.texts)
    alerts += t.find("no hubo flujo") != std::string::npos;
  CHECK_EQ(alerts, 1);
}

TEST_CASE("si el nodo reinicia y vuelve apagado, el master reafirma la orden") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  c.controllers = {hygrostat()};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 80.0f, s.ms()); };
  sim.start_at(10 * H);
  sim.room.on_device_state("potencia1/deshumidificador", true, sim.wall(), sim.ms());  // eco del nodo
  sim.run_until(10 * H + 60);
  sim.room.on_device_state("potencia1/deshumidificador", false, sim.wall(), sim.ms());  // reinició: ALWAYS_OFF
  sim.run_until(10 * H + 70);
  CHECK_EQ(count_commands(sim, "potencia1/deshumidificador", true), 2);
  CHECK_EQ(sim.cause_of("potencia1/deshumidificador", true, 1), std::string("reafirma controlador:hr (demand)"));
  sim.run_until(10 * H + 90);
  CHECK_EQ(count_commands(sim, "potencia1/deshumidificador", true), 2);  // no más de una cada 30 s
}

TEST_CASE("banda 0 no prende juntas dos salidas opuestas ni conmuta cada segundo") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"aire", {"potencia1/aire"}}, {"calefactor", {"potencia1/calefactor"}}};
  ControllerConfig t;
  t.id = "temp";
  t.variable = Variable::TEMP;
  t.source = {SourceOp::SINGLE, {"clima1"}};
  t.targets = {{"vege", {25.0f, 25.0f}}};
  t.outputs = {{"aire", Direction::LOWERS}, {"calefactor", Direction::RAISES}};  // band queda en 0
  c.controllers = {t};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/temp", 25.0f, s.ms()); };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 60);
  CHECK_EQ(count_commands(sim, "potencia1/aire", true), 0);
  CHECK_EQ(count_commands(sim, "potencia1/calefactor", true), 0);
}

TEST_CASE("dos avisos distintos en la misma regla salen los dos") {
  Sim sim;
  RoomConfig c;
  Action a;
  a.kind = ActionKind::NOTIFY;
  a.text = "primero";
  Action b = a;
  b.text = "segundo";
  c.rules = {at_time("dos", 12 * 60, {a, b})};
  sim.room.configure(c);
  sim.start_at(11 * H + 59 * M);
  sim.run_until(12 * H + 1);
  CHECK_EQ(sim.notifier.texts.size(), 2U);
  for (const auto &rec : sim.log.records)
    CHECK(rec.value.find("silenciado") == std::string::npos);
}

TEST_CASE("fase por VPD o por HR: el controlador de la otra variable no prende nada, y en cuanto la fase pasa a su modo, gobierna") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  ControllerConfig hr = hygrostat();
  hr.targets.clear();  // sin objetivo propio: toma el de la fase, si la franja fija HR
  c.controllers = {hr};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) { s.room.on_sensor("clima1/rh", 80.0f, s.ms()); };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 60);
  CHECK_EQ(sim.when("potencia1/deshumidificador", true), -1);  // vege va por VPD: el de HR queda inactivo

  CHECK(sim.room.set_phase("secado", sim.wall(), sim.ms()));  // secado va por HR: 60 %
  sim.run_until(10 * H + 120);
  CHECK(sim.when("potencia1/deshumidificador", true) >= 10 * H + 60);
}

TEST_CASE("fase por VPD o por HR: el controlador de la otra variable suelta la salida en vez de reclamarla apagada, y no le gana al que sí gobierna") {
  Sim sim;
  RoomConfig c;
  c.roles = {{"deshumidificador", {"potencia1/deshumidificador"}}};
  ControllerConfig hr = hygrostat("hr");
  hr.targets.clear();  // sin objetivo propio: toma el de la fase sólo si la franja fija HR
  ControllerConfig vpd = hygrostat("vpd");
  vpd.variable = Variable::VPD;
  vpd.targets.clear();
  vpd.band = 0.1f;
  vpd.outputs = {{"deshumidificador", Direction::RAISES}};  // el deshumidificador sube el VPD
  c.controllers = {hr, vpd};
  sim.room.configure(c);
  sim.each_second = [](Sim &s) {
    s.room.on_sensor("clima1/temp", 25.0f, s.ms());
    s.room.on_sensor("clima1/rh", 80.0f, s.ms());  // 0,63 kPa: húmedo para el 1,1 de vege
  };
  sim.start_at(10 * H);
  sim.run_until(10 * H + 60);
  // vege va por VPD: gobierna el de VPD, el de HR queda inactivo y no pide apagar
  CHECK(sim.when("potencia1/deshumidificador", true) >= 10 * H);
  CHECK_EQ(sim.when("potencia1/deshumidificador", false, 1), -1);

  // Sólo el de HR: no reclama la salida (ni siquiera para apagarla), así que no figura como su dueño.
  c.controllers = {hr};
  sim.room.configure(c);
  sim.run_until(10 * H + 120);
  for (const auto &v : sim.room.output_views(sim.ms()))
    CHECK(v.key != "potencia1/deshumidificador" || v.owner != "controlador");
}
