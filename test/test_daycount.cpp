// Contadores del día por controlador (minutos en banda y fuera; día = luces prendidas, el resto noche)
// y hoja mojada de la sala (minutos con VPD de hoja <= 0, antes del recorte a 0).
#include <cstdint>
#include <string>
#include <vector>

#include "controller.h"
#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {

// Avanza un minuto de pared y publica la lectura en ese instante, después corre el controlador.
struct WallFeed {
  SignalTable signals;
  PhaseTable phases;
  LightState light{LightState::ON};
  float leaf_offset{0.0f};  // el offset de hoja de la sala que ya resolvió la sala (con luz)
  uint32_t now{0};
  int32_t day{0};
  int32_t sec{0};

  ControllerContext ctx() {
    ControllerContext c;
    c.signals = &this->signals;
    c.now_ms = this->now;
    c.phase = &this->phases.active();
    c.light = this->light;
    c.leaf_offset_c = this->leaf_offset;
    c.wall_day = this->day;
    c.sec_of_day = this->sec;
    return c;
  }
  void move_to(int32_t day, int32_t minute, int32_t second = 0) {
    this->now += 1000;
    this->day = day;
    this->sec = minute * 60 + second;
  }
  ControllerStep rh_min(Controller &ctrl, float rh, int32_t day, int32_t minute, int32_t second = 0) {
    this->move_to(day, minute, second);
    this->signals.set("clima1/rh", rh, this->now);
    return ctrl.step(this->ctx());
  }
  ControllerStep air_min(Controller &ctrl, float temp, float rh, int32_t day, int32_t minute) {
    this->move_to(day, minute);
    this->signals.set("clima1/temp", temp, this->now);
    this->signals.set("clima1/rh", rh, this->now);
    return ctrl.step(this->ctx());
  }
};

// Higrostato: objetivo 50 % de día y de noche, banda total 5 (47.5–52.5, bordes incluidos).
ControllerConfig rh_controller() {
  ControllerConfig c;
  c.id = "hr";
  c.variable = Variable::RH;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {50.0f, 50.0f}}};
  c.band = 5.0f;
  c.outputs = {{"deshumidificador", Direction::LOWERS}};
  return c;
}

// Controlador de VPD con objetivo 1 kPa, que mira `point`.
ControllerConfig vpd_controller(const char *id, const char *role, const char *point = "clima1") {
  ControllerConfig c;
  c.id = id;
  c.variable = Variable::VPD;
  c.source = {SourceOp::SINGLE, {point}};
  c.targets = {{"vege", {1.0f, 1.0f}}};
  c.band = 0.2f;
  c.outputs = {{role, Direction::RAISES}};
  return c;
}

// Sala con un equipo por controlador (cada rol va a su propio device). `leaf_offset_c`: el offset de hoja de la
// sala (negativo = hoja más fría que el aire); vale con las luces prendidas, y al mediodía lo están (vege 18/6).
RoomConfig room_with(const std::vector<ControllerConfig> &list, float leaf_offset_c = 0.0f) {
  RoomConfig r;
  r.leaf_offset_c = leaf_offset_c;
  for (const auto &c : list) {
    const std::string role = c.outputs[0].role;
    r.roles[role] = {role + "/out"};
  }
  r.controllers = list;
  return r;
}

// Un minuto de pared en la sala: publica T y HR del aire y corre la sala a esa hora. clima2 queda siempre seco
// (20 °C / 50 %: con hoja 2 °C más fría, VPD de hoja ~0,9 kPa).
void room_minute(Room &r, uint32_t &ms, float temp, float rh, int32_t day, int32_t minute) {
  ms += 1000;
  r.on_sensor("clima1/temp", temp, ms);
  r.on_sensor("clima1/rh", rh, ms);
  r.on_sensor("clima2/temp", 20.0f, ms);
  r.on_sensor("clima2/rh", 50.0f, ms);
  r.tick(at(minute / 60, minute % 60, 0, day), ms);
}

}  // namespace

TEST_CASE("conteo: de día y de noche se cuentan aparte, en banda y fuera") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.light = LightState::ON;
  f.rh_min(ctrl, 52.5f, 0, 720);  // día, borde superior incluido: |52.5 - 50| <= 5/2
  f.rh_min(ctrl, 60.0f, 0, 721);  // día, fuera
  CHECK_EQ(ctrl.today().day.in, 1u);
  CHECK_EQ(ctrl.today().day.total, 2u);
  CHECK_EQ(ctrl.today().night.total, 0u);
  f.light = LightState::OFF;
  f.rh_min(ctrl, 50.0f, 0, 1380);  // noche, en banda
  f.rh_min(ctrl, 52.6f, 0, 1381);  // noche, más allá del semiancho: fuera
  CHECK_EQ(ctrl.today().night.in, 1u);
  CHECK_EQ(ctrl.today().night.total, 2u);
  CHECK_EQ(ctrl.today().day.total, 2u);  // lo de noche no toca el día
}

TEST_CASE("conteo: ambos bordes de media banda suman dentro y justo afuera no") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.rh_min(ctrl, 47.5f, 0, 720);
  f.rh_min(ctrl, 52.5f, 0, 721);
  f.rh_min(ctrl, 47.4f, 0, 722);
  f.rh_min(ctrl, 52.6f, 0, 723);
  CHECK_EQ(ctrl.today().day.in, 2u);
  CHECK_EQ(ctrl.today().day.total, 4u);
}

TEST_CASE("conteo: un minuto suma una sola vez aunque el controlador corra varias veces") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.rh_min(ctrl, 52.0f, 0, 720, 0);
  f.rh_min(ctrl, 52.0f, 0, 720, 20);
  f.rh_min(ctrl, 52.0f, 0, 720, 50);
  CHECK_EQ(ctrl.today().day.total, 1u);
  f.rh_min(ctrl, 52.0f, 0, 721, 0);
  CHECK_EQ(ctrl.today().day.total, 2u);
}

TEST_CASE("conteo: un minuto sin dato no suma, y el dato que llega después en ese minuto sí") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.move_to(0, 720);
  const ControllerStep s = ctrl.step(f.ctx());  // sin lectura publicada
  CHECK(!s.no_data);  // espera sin dato: todavía no apaga ni avisa
  CHECK(s.why == ControllerWhy::NO_DATA);
  CHECK(s.demands.empty());
  CHECK_EQ(ctrl.today().day.total, 0u);
  f.rh_min(ctrl, 52.0f, 0, 720, 30);
  CHECK_EQ(ctrl.today().day.total, 1u);
}

TEST_CASE("conteo: sin hora de pared no suma ni borra lo ya contado") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.rh_min(ctrl, 52.0f, 0, 720);
  CHECK_EQ(ctrl.today().day.total, 1u);
  f.day = -1;
  f.sec = -1;
  f.now += 1000;
  f.signals.set("clima1/rh", 52.0f, f.now);
  ctrl.step(f.ctx());
  CHECK_EQ(ctrl.today().day.total, 1u);
}

TEST_CASE("conteo: el día de pared no borra; el mismo minuto de otro día cuenta de nuevo") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.rh_min(ctrl, 52.0f, 0, 720);
  f.rh_min(ctrl, 60.0f, 0, 721);
  CHECK_EQ(ctrl.today().day.total, 2u);
  f.rh_min(ctrl, 52.0f, 1, 720);  // día nuevo, mismo minuto: suma a la misma franja de luz
  CHECK_EQ(ctrl.today().day.in, 2u);
  CHECK_EQ(ctrl.today().day.total, 3u);
}

TEST_CASE("conteo: el CO2 sin inyección de noche igual ve la noche y el día siguiente arranca de cero") {
  WallFeed f;
  ControllerConfig c;
  c.id = "co2";
  c.variable = Variable::CO2;
  c.source = {SourceOp::SINGLE, {"gas"}};
  c.targets = {{"vege", {1000.0f, 1000.0f}}};
  c.band = 100.0f;
  c.outputs = {{"co2_valvula", Direction::RAISES}};
  Controller ctrl(c);
  const auto co2_min = [&](float ppm, int32_t day, int32_t minute) {
    f.move_to(day, minute);
    f.signals.set("gas/co2", ppm, f.now);
    return ctrl.step(f.ctx());
  };
  f.light = LightState::ON;
  co2_min(1000.0f, 0, 600);
  co2_min(1000.0f, 0, 601);
  CHECK_EQ(ctrl.today().day.total, 2u);
  f.light = LightState::OFF;
  const ControllerStep noche = co2_min(1000.0f, 0, 1200);
  CHECK(noche.why == ControllerWhy::CO2_LIGHTS_OFF);
  CHECK_EQ(ctrl.today().night.total, 0u);  // de noche no cuenta: no hay inyección
  f.light = LightState::ON;
  co2_min(500.0f, 1, 360);
  CHECK_EQ(ctrl.today().day.total, 1u);    // el día nuevo arranca de cero
  CHECK_EQ(ctrl.today().day.in, 0u);
  CHECK_EQ(ctrl.today().last_day.total, 2u);
}

TEST_CASE("conteo: al volver una franja, la anterior queda en last_* y la nueva arranca de cero") {
  WallFeed f;
  Controller ctrl(rh_controller());
  f.light = LightState::ON;
  f.rh_min(ctrl, 52.0f, 0, 600);
  f.rh_min(ctrl, 60.0f, 0, 601);
  f.light = LightState::OFF;
  f.rh_min(ctrl, 50.0f, 0, 1200);
  CHECK_EQ(ctrl.today().day.total, 2u);  // de noche el día sigue mostrando el último
  CHECK_EQ(ctrl.today().night.total, 1u);
  f.light = LightState::ON;
  f.rh_min(ctrl, 50.0f, 1, 360);
  CHECK_EQ(ctrl.today().day.total, 1u);
  CHECK_EQ(ctrl.today().last_day.in, 1u);
  CHECK_EQ(ctrl.today().last_day.total, 2u);
  CHECK_EQ(ctrl.today().night.total, 1u);  // la noche no cambia hasta que vuelva
  CHECK_EQ(ctrl.today().last_night.total, 0u);
}

TEST_CASE("hoja: el VPD de hoja <= 0 llega crudo al paso y el de control queda en 0") {
  WallFeed f;
  Controller humedo(vpd_controller("vpd-humedo", "deshumidificador"));  // aire 20 °C / 95 %: hoja más fría, VPD < 0
  f.leaf_offset = -2.0f;
  const ControllerStep wet = f.air_min(humedo, 20.0f, 95.0f, 0, 720);
  CHECK(wet.active);
  CHECK(wet.raw_value <= 0.0f);
  CHECK_NEAR(wet.value, 0.0, 1e-6);
  Controller seco(vpd_controller("vpd-seco", "deshumidificador"));  // aire 20 °C / 50 %: VPD > 0
  f.leaf_offset = 0.0f;
  const ControllerStep dry = f.air_min(seco, 20.0f, 50.0f, 0, 720);
  CHECK(dry.raw_value > 0.0f);
}

TEST_CASE("hoja: los minutos con VPD de hoja <= 0 suman uno por minuto y el día nuevo los borra") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(room_with({vpd_controller("vpd", "deshumidificador")}, -2.0f));  // aire 20 °C / 95 %: hoja húmeda
  uint32_t ms = 0;
  room_minute(r, ms, 20.0f, 95.0f, 0, 720);
  room_minute(r, ms, 20.0f, 95.0f, 0, 721);
  room_minute(r, ms, 20.0f, 95.0f, 0, 721);  // mismo minuto: no suma
  CHECK_EQ(r.leaf_wet_min(), 2u);
  room_minute(r, ms, 20.0f, 95.0f, 1, 720);  // día nuevo: vuelve a cero y cuenta este minuto
  CHECK_EQ(r.leaf_wet_min(), 1u);
}

TEST_CASE("hoja: con VPD de hoja positivo el contador queda en cero") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(room_with({vpd_controller("vpd", "deshumidificador")}, 0.0f));  // aire 20 °C / 95 %: hoja seca
  uint32_t ms = 0;
  room_minute(r, ms, 20.0f, 95.0f, 0, 720);
  room_minute(r, ms, 20.0f, 95.0f, 0, 721);
  CHECK_EQ(r.leaf_wet_min(), 0u);
}

TEST_CASE("hoja: sin ningún VPD el contador queda en cero") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(room_with({rh_controller()}));
  uint32_t ms = 0;
  room_minute(r, ms, 20.0f, 95.0f, 0, 720);
  CHECK_EQ(r.leaf_wet_min(), 0u);
}

TEST_CASE("hoja: cuenta el primer VPD habilitado, en orden de config") {
  // El offset es uno para la sala (-2 °C); lo que cambia es el punto que mira cada controlador: clima1 húmedo
  // (20 °C / 95 %) o clima2 seco (20 °C / 50 %).
  // Húmedo deshabilitado antes que un seco habilitado: el primero habilitado es el seco, no cuenta.
  {
    cptest::FakeIo io;
    Room r(&io, nullptr, nullptr);
    ControllerConfig humedo_off = vpd_controller("vpd-off", "deshumidificador");
    humedo_off.enabled = false;
    r.configure(room_with({humedo_off, vpd_controller("vpd-seco", "aire", "clima2")}, -2.0f));
    uint32_t ms = 0;
    room_minute(r, ms, 20.0f, 95.0f, 0, 720);
    room_minute(r, ms, 20.0f, 95.0f, 0, 721);
    CHECK_EQ(r.leaf_wet_min(), 0u);
  }
  // Húmedo deshabilitado antes que un húmedo habilitado: cuenta el habilitado.
  {
    cptest::FakeIo io;
    Room r(&io, nullptr, nullptr);
    ControllerConfig humedo_off = vpd_controller("vpd-off", "deshumidificador", "clima2");
    humedo_off.enabled = false;
    r.configure(room_with({humedo_off, vpd_controller("vpd-humedo", "aire")}, -2.0f));
    uint32_t ms = 0;
    room_minute(r, ms, 20.0f, 95.0f, 0, 720);
    room_minute(r, ms, 20.0f, 95.0f, 0, 721);
    CHECK_EQ(r.leaf_wet_min(), 2u);
  }
  // Seco habilitado antes que húmedo habilitado: gana el primero en orden de config (el seco).
  {
    cptest::FakeIo io;
    Room r(&io, nullptr, nullptr);
    r.configure(room_with({vpd_controller("vpd-seco", "deshumidificador", "clima2"), vpd_controller("vpd-humedo", "aire")}, -2.0f));
    uint32_t ms = 0;
    room_minute(r, ms, 20.0f, 95.0f, 0, 720);
    room_minute(r, ms, 20.0f, 95.0f, 0, 721);
    CHECK_EQ(r.leaf_wet_min(), 0u);
  }
}

// Reconfigurar (guardar cualquier sección) rehace los controladores: lo que estaba corriendo se conserva.
namespace {
uint32_t minutes_today(const Controller &c) { return c.today().day.total + c.today().night.total; }
}  // namespace

TEST_CASE("reconfigurar: guardar otra sección no apaga un lazo prendido dentro de la banda") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  const RoomConfig cfg = room_with({rh_controller()});  // objetivo 50 %, banda total 5: prende en 52.5 %, para en 47.5 %
  r.configure(cfg);
  uint32_t ms = 0;
  room_minute(r, ms, 20.0f, 56.0f, 0, 720);  // 56 >= 52.5: el deshumidificador prende
  CHECK(r.controller_steps()[0].demands[0].on);
  room_minute(r, ms, 20.0f, 51.0f, 0, 721);  // dentro del nuevo semiancho: perder el estado ya no lo rearranca
  CHECK(r.controller_steps()[0].demands[0].on);
  r.configure(cfg);  // guardar otra sección: reaplica la config de toda la sala
  room_minute(r, ms, 20.0f, 51.0f, 0, 722);
  CHECK(r.controller_steps()[0].demands[0].on);
  CHECK_EQ(minutes_today(r.controllers()[0]), 3u);  // el conteo del día sigue, no vuelve a cero
}

TEST_CASE("reconfigurar: el promedio sigue al guardar otra sección y empieza de cero si cambia lo que se mide") {
  ControllerConfig c = rh_controller();
  c.avg_ms = 600000;
  c.source.points = {"sala"};
  RoomConfig cfg = room_with({c});
  cfg.virtuals = {VirtualSensor{"sala", {SourceOp::FIRST, {"clima1"}}, false, ""}};
  // 5 min en 52 % (debajo de los 52,5 donde prende), se guarda `nueva` y llega una lectura suelta de `rh`.
  const auto tras_guardar = [&cfg](const RoomConfig &nueva, float rh) {
    cptest::FakeIo io;
    Room r(&io, nullptr, nullptr);
    r.configure(cfg);
    uint32_t ms = 0;
    for (int i = 0; i < 300; i++) room_minute(r, ms, 20.0f, 52.0f, 0, 720);
    r.configure(nueva);
    room_minute(r, ms, 20.0f, rh, 0, 721);
    return r.controller_steps()[0];
  };
  const ControllerStep igual = tras_guardar(cfg, 56.0f);
  CHECK(igual.value < 52.5f);
  CHECK(!igual.demands[0].on);

  RoomConfig otro_miembro = cfg;  // clima2 está siempre en 50 %
  otro_miembro.virtuals[0].source.points = {"clima2"};
  CHECK_NEAR(tras_guardar(otro_miembro, 52.0f).value, 50.0, 1e-3);
  RoomConfig hoja = cfg;
  hoja.leaf_offset_c = -2.0f;
  CHECK_NEAR(tras_guardar(hoja, 56.0f).value, 56.0, 1e-3);
  RoomConfig offset = cfg;
  offset.sensor_offsets["clima1/rh"] = 3.0f;
  CHECK_NEAR(tras_guardar(offset, 52.0f).value, 55.0, 1e-3);
}

TEST_CASE("reconfigurar: el conteo del día sigue; el que cambia de variable arranca de cero") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  const RoomConfig cfg = room_with({rh_controller()});
  r.configure(cfg);
  uint32_t ms = 0;
  room_minute(r, ms, 20.0f, 52.0f, 0, 720);
  room_minute(r, ms, 20.0f, 52.0f, 0, 721);
  r.configure(cfg);  // mismo id y misma variable
  room_minute(r, ms, 20.0f, 52.0f, 0, 722);
  CHECK_EQ(minutes_today(r.controllers()[0]), 3u);
  ControllerConfig vpd = rh_controller();  // mismo id "hr", otra variable
  vpd.variable = Variable::VPD;
  vpd.targets = {{"vege", {1.0f, 1.0f}}};
  vpd.band = 0.2f;
  r.configure(room_with({vpd}));
  room_minute(r, ms, 20.0f, 52.0f, 0, 723);
  CHECK_EQ(minutes_today(r.controllers()[0]), 1u);  // cambió de variable: cuenta desde cero
}
