#include <cmath>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "light.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {
struct PoweredLights {
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};
  RoomConfig config;
  const std::string dim = "cp-potencia/luces_dim";
  PoweredLights() {
    config.light_power_key = "cp-potencia/lamparas";
    config.output_sources[config.light_power_key] = {"cp-potencia", "switch/Lamparas"};
    config.output_sources[dim] = {"cp-potencia", "light/Luces"};
    config.roles["luz"] = {dim};
    config.dimmable_outputs.insert(dim);
    room.configure(config);
    Phase phase = room.phases().active();
    phase.light_pct = 55;
    CHECK(room.phases().upsert(phase));
  }
};
}  // namespace

TEST_CASE("luz: reinicio con lamparas prendidas espera el reporte sin cortar el dimmer") {
  PoweredLights b;
  // El master reinicia; las lámparas siguen ON, pero su reporte llega un segundo después.
  b.room.on_device_state(b.dim, true, at(10, 0), 1000);
  b.room.tick(at(10, 0), 1000);
  CHECK(!b.room.light_preparing());
  CHECK(b.io.to(b.dim).empty());
  CHECK(b.io.to(b.config.light_power_key).empty());

  b.room.on_device_state(b.config.light_power_key, true, at(10, 0, 1), 2000);
  b.room.tick(at(10, 0, 1), 2000);
  CHECK(!b.room.light_preparing());
  bool level_applied = false;
  for (const auto &command : b.io.to(b.dim)) {
    CHECK(command.kind != CommandKind::SWITCH || command.on);
    if (command.kind == CommandKind::DIM) {
      CHECK_EQ(command.level_pct, 55.0f);
      level_applied = true;
    }
  }
  CHECK(level_applied);
}

TEST_CASE("luz: alimentacion ON antes del primer tick no prepara") {
  PoweredLights b;
  b.room.on_device_state(b.config.light_power_key, true, at(10, 0), 1000);
  b.room.tick(at(10, 0), 1000);
  CHECK(!b.room.light_preparing());
  CHECK(!b.io.to(b.dim).empty());
  for (const auto &command : b.io.to(b.dim))
    CHECK(command.kind != CommandKind::SWITCH || command.on);
}

TEST_CASE("luz: primer reporte OFF prepara y el ON libera el dimmer sin esperar su eco") {
  PoweredLights b;
  b.room.tick(at(10, 0), 1000);
  CHECK(b.io.sent.empty());
  b.room.on_device_state(b.config.light_power_key, false, at(10, 0, 1), 2000);
  b.room.tick(at(10, 0, 1), 2000);
  CHECK(b.room.light_preparing());
  const auto preparing = b.io.to(b.dim);
  CHECK_EQ(preparing.size(), 1U);
  if (!preparing.empty()) {
    CHECK(preparing[0].kind == CommandKind::SWITCH);
    CHECK(!preparing[0].on);
    CHECK_EQ(preparing[0].cause, std::string("Preparando luces"));
  }
  const auto power = b.io.to(b.config.light_power_key);
  CHECK_EQ(power.size(), 1U);
  if (!power.empty()) CHECK(power[0].on);
  b.io.sent.clear();
  b.room.on_device_state(b.config.light_power_key, true, at(10, 0, 2), 3000);
  b.room.tick(at(10, 0, 2), 3000);
  CHECK(!b.room.light_preparing());
  const auto resumed = b.io.to(b.dim);
  CHECK_EQ(resumed.size(), 2U);
  if (resumed.size() == 2U) {
    CHECK(resumed[0].kind == CommandKind::SWITCH && resumed[0].on);
    CHECK(resumed[1].kind == CommandKind::DIM);
    CHECK_EQ(resumed[1].level_pct, 55.0f);
  }
}

TEST_CASE("luz: sin reporte espera 60 s desde el primer tick incluso con rollover y luego prepara") {
  for (uint32_t start : {0U, 1000U, UINT32_MAX - 30000U}) {
    PoweredLights b;
    b.room.tick(at(10, 0), start);
    b.room.tick(at(10, 0, 59), start + kLightPowerObservationWaitMs - 1);
    CHECK(!b.room.light_preparing());
    CHECK(b.io.sent.empty());
    // Una reconfiguración no reinicia la gracia.
    b.room.configure(b.config);
    b.room.tick(at(10, 1), start + kLightPowerObservationWaitMs);
    CHECK(b.room.light_preparing());
    const auto dim = b.io.to(b.dim);
    CHECK_EQ(dim.size(), 1U);
    if (!dim.empty()) {
      CHECK(!dim[0].on);
      CHECK_EQ(dim[0].cause, std::string("Preparando luces"));
    }
    const auto power = b.io.to(b.config.light_power_key);
    CHECK_EQ(power.size(), 1U);
    if (!power.empty()) CHECK(power[0].on);
    b.room.tick(at(10, 2), start);  // otra vuelta de millis no rearma la espera vencida
    CHECK(b.room.light_preparing());
  }
}

TEST_CASE("luz: mantenimiento corta aun sin el primer reporte de alimentacion") {
  PoweredLights b;
  b.room.set_light_maintenance(true);
  b.room.tick(at(10, 0), 1000);
  CHECK(!b.room.light_preparing());
  for (const auto &output : {b.dim, b.config.light_power_key}) {
    const auto commands = b.io.to(output);
    CHECK_EQ(commands.size(), 1U);
    if (!commands.empty()) {
      CHECK(commands[0].kind == CommandKind::SWITCH);
      CHECK(!commands[0].on);
      CHECK(commands[0].cause.find("mantenimiento") != std::string::npos);
    }
  }
}

TEST_CASE("luz: OFF de regla conserva prioridad durante la espera y al vencer") {
  for (bool known : {false, true}) for (uint32_t duration : {0U, 120000U}) {
    PoweredLights b;
    Rule rule;
    rule.id = "corte";
    rule.trigger.kind = TriggerKind::SENSOR;
    rule.trigger.key = "clima/lux";
    rule.trigger.value = 100;
    Action off;
    off.output = b.config.light_power_key;
    off.on = false;
    off.duration_ms = duration;
    rule.actions = {off};
    if (duration != 0) {
      off.output = b.dim;
      rule.actions.push_back(off);
    }
    b.config.rules = {rule};
    b.room.configure(b.config);
    if (known) b.room.on_device_state(b.config.light_power_key, true, at(10, 0), 0);
    b.room.on_sensor("clima/lux", 0, 0);
    b.room.tick(at(10, 0), 0);
    b.io.sent.clear();
    b.room.on_sensor("clima/lux", 1000, 1000);
    b.room.tick(at(10, 0, 1), 1000);
    b.room.tick(at(10, 1), kLightPowerObservationWaitMs);
    const auto power = b.io.to(b.config.light_power_key);
    CHECK(!power.empty());
    for (const auto &command : power) {
      CHECK(!command.on);
      CHECK(command.cause.find("regla:corte") != std::string::npos);
    }
    if (!known && duration != 0) {
      const auto dim = b.io.to(b.dim);
      CHECK(!dim.empty());
      for (const auto &command : dim) CHECK(!command.on);
    }
  }
}

TEST_CASE("luz: la espera no impide reafirmar un OFF de regla pendiente tras vencer su plazo") {
  PoweredLights b;
  Rule rule;
  rule.id = "corte";
  rule.trigger.kind = TriggerKind::SENSOR;
  rule.trigger.key = "clima/lux";
  rule.trigger.value = 100;
  Action off;
  off.output = b.dim;
  off.on = false;
  off.duration_ms = 1000;
  rule.actions = {off};
  b.room.rules().set_rules({rule});
  b.room.on_sensor("clima/lux", 0, 0);
  b.room.tick(at(10, 0), 0);
  b.room.on_sensor("clima/lux", 1000, 1000);
  b.room.tick(at(10, 0, 1), 1000);
  b.io.sent.clear();
  b.room.tick(at(10, 0, 2), 2000);
  b.room.tick(at(10, 0, 7), 7000);
  const auto commands = b.io.to(b.dim);
  CHECK_EQ(commands.size(), 1U);
  if (!commands.empty()) {
    CHECK(commands[0].kind == CommandKind::SWITCH && !commands[0].on);
    CHECK(commands[0].cause.find("reafirma corte pendiente") != std::string::npos);
  }
}

TEST_CASE("luz: output_views incluye alimentacion sin rol al preparar luces sin duplicar salidas") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig config;
  config.light_power_key = "cp-potencia/lamparas";
  config.output_sources[config.light_power_key] = {"cp-potencia", "switch/Lamparas"};
  config.output_sources["cp-luz/luz"] = {"cp-luz", "light/Luz"};
  config.roles["luz"] = {"cp-luz/luz"};
  config.dimmable_outputs.insert("cp-luz/luz");
  room.configure(config);
  room.on_device_state(config.light_power_key, false, at(10, 0), 1000);
  room.tick(at(10, 0), 1000);

  CHECK(room.light_preparing());
  CHECK(!room.arbiter().resolve(config.light_power_key).known);
  const auto commands = io.to(config.light_power_key);
  CHECK_EQ(commands.size(), 1U);
  if (!commands.empty()) {
    CHECK(commands[0].on);
    CHECK_EQ(commands[0].cause, std::string("preparar luces"));
  }

  unsigned power_count = 0;
  unsigned light_count = 0;
  for (const auto &view : room.output_views(1000)) {
    if (view.key == "cp-luz/luz") ++light_count;
    if (view.key != config.light_power_key) continue;
    ++power_count;
    CHECK(view.on);
    CHECK_EQ(view.owner, std::string("base"));
    CHECK_EQ(view.cause, std::string("preparar luces"));
  }
  CHECK_EQ(power_count, 1U);
  CHECK_EQ(light_count, 1U);
}

namespace {

const float NO_LUX = std::nanf("");

struct Seen {
  LightEvent event;
  int32_t sec_of_day;
};

// Recorre un día y medio minuto a minuto y junta los eventos.
std::vector<Seen> run_schedule(Light &light, int64_t from_s, int64_t to_s) {
  std::vector<Seen> seen;
  for (int64_t s = from_s; s <= to_s; s += 60) {
    const WallTime w = cptest::at_second(s);
    const LightEvent e = light.update(w, static_cast<uint32_t>(s * 1000), NO_LUX);
    if (e != LightEvent::NONE)
      seen.push_back({e, w.sec_of_day});
  }
  return seen;
}

}  // namespace

TEST_CASE("luz: 18/6 que cruza medianoche prende 18:00 y apaga 12:00") {
  Light light;
  light.set_schedule({18 * 60, 18 * 60});
  // Arranca a las 13:00 del día 0 y recorre hasta las 13:00 del día 1.
  const auto seen = run_schedule(light, 13 * 3600, 86400 + 13 * 3600);
  CHECK_EQ(seen.size(), 2U);
  if (seen.size() != 2U)
    return;
  CHECK(seen[0].event == LightEvent::TURNED_ON);
  CHECK_EQ(seen[0].sec_of_day, 18 * 3600);
  CHECK(seen[1].event == LightEvent::TURNED_OFF);
  CHECK_EQ(seen[1].sec_of_day, 12 * 3600);

  CHECK(schedule_is_on(light.schedule(), 0));             // medianoche: prendidas
  CHECK(schedule_is_on(light.schedule(), 11 * 3600 + 59 * 60));
  CHECK(!schedule_is_on(light.schedule(), 12 * 3600));
  CHECK(!schedule_is_on(light.schedule(), 17 * 3600 + 59 * 60));
}

TEST_CASE("luz: la primera hora válida fija el estado sin inventar un evento") {
  Light light;
  light.set_schedule({6 * 60, 18 * 60});
  CHECK(light.update(at(10, 0), 1000, NO_LUX) == LightEvent::NONE);
  CHECK(light.state() == LightState::ON);
}

TEST_CASE("fases: vege -> flora cambia el horario") {
  PhaseTable table;
  Light light;
  light.set_schedule(schedule_of(table.active()));  // vege 06:00-24:00
  CHECK(light.update(at(20, 0), 1000, NO_LUX) == LightEvent::NONE);
  CHECK(light.state() == LightState::ON);

  CHECK(table.activate("flora"));
  light.set_schedule(schedule_of(table.active()));  // flora 06:00-18:00
  CHECK(light.update(at(20, 0, 1), 2000, NO_LUX) == LightEvent::TURNED_OFF);
  CHECK_EQ(light.seconds_until_on(at(20, 0, 1), 2000), 10 * 3600 - 1);
}

TEST_CASE("fases: con 06:00 en todas, vege -> flora sólo adelanta el apagado") {
  PhaseTable table;
  const LightSchedule vege = schedule_of(*table.find("vege"));
  const LightSchedule flora = schedule_of(*table.find("flora"));
  // El inicio del día no se corre.
  CHECK_EQ(schedule_seconds_until_on(vege, 0), 6 * 3600);
  CHECK_EQ(schedule_seconds_until_on(flora, 0), 6 * 3600);
  // El apagado pasa de 24:00 a 18:00.
  CHECK_EQ(schedule_seconds_until_off(vege, 6 * 3600), 18 * 3600);
  CHECK_EQ(schedule_seconds_until_off(flora, 6 * 3600), 12 * 3600);
}

TEST_CASE("luz: sin hora válida no dispara nada por horario") {
  Light light;
  light.set_schedule({6 * 60, 12 * 60});
  for (uint32_t ms = 0; ms < 3U * 86400U * 1000U; ms += 60U * 1000U)
    CHECK(light.update(cptest::no_time(), ms, NO_LUX) == LightEvent::NONE);
  CHECK(light.state() == LightState::OFF);
  CHECK_EQ(light.seconds_until_on(cptest::no_time(), 0), -1);
  CHECK_EQ(light.seconds_since_on(cptest::no_time(), 0), -1);
}

TEST_CASE("luz: secado (apagada) y 24/0 no prevén eventos") {
  Light off;
  off.set_schedule({6 * 60, 0});
  CHECK(off.update(at(12, 0), 0, NO_LUX) == LightEvent::NONE);
  CHECK(off.state() == LightState::OFF);
  CHECK_EQ(off.seconds_until_on(at(12, 0), 0), -1);

  Light always;
  always.set_schedule({6 * 60, 24 * 60});
  always.update(at(3, 0), 0, NO_LUX);
  CHECK(always.state() == LightState::ON);
  CHECK_EQ(always.seconds_until_off(at(3, 0), 0), -1);
}

TEST_CASE("luz sensor: no rebota en el umbral") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  CHECK(light.update(cptest::no_time(), 0, 5.0f) == LightEvent::NONE);  // fija OFF
  CHECK(light.state() == LightState::OFF);

  int ons = 0;
  int offs = 0;
  const float readings[] = {990, 1010, 995, 1005, 999, 1001, 1500, 999, 201, 1000, 199, 201, 199, 210};
  uint32_t ms = 0;
  for (float lux : readings) {
    ms += 1000;
    const LightEvent e = light.update(cptest::no_time(), ms, lux);
    ons += e == LightEvent::TURNED_ON;
    offs += e == LightEvent::TURNED_OFF;
  }
  CHECK_EQ(ons, 1);
  CHECK_EQ(offs, 1);
  CHECK(light.state() == LightState::OFF);
}

TEST_CASE("luz sensor: funciona sin hora válida y sin dato queda desconocida") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  light.update(cptest::no_time(), 0, 0.0f);
  CHECK(light.update(cptest::no_time(), 1000, 20000.0f) == LightEvent::TURNED_ON);
  CHECK(light.update(cptest::no_time(), 2000, NO_LUX) == LightEvent::NONE);
  CHECK(light.state() == LightState::UNKNOWN);
}

TEST_CASE("luz: 60 min antes de que prendan, modo horario") {
  Light light;
  light.set_schedule({6 * 60, 18 * 60});
  CHECK_EQ(light.seconds_until_on(at(5, 0), 0), 3600);
  // Cruza medianoche: prenden a las 00:30, una hora antes son las 23:30.
  light.set_schedule({30, 12 * 60});
  CHECK_EQ(light.seconds_until_on(at(23, 30), 0), 3600);
  CHECK_EQ(light.seconds_until_off(at(12, 30), 0), 0);
}

TEST_CASE("luz: 60 min antes de que prendan, modo sensor (último ciclo + 24 h)") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  const uint32_t day_ms = 86400U * 1000U;
  light.update(cptest::no_time(), 0, 0.0f);
  CHECK_EQ(light.seconds_until_on(cptest::no_time(), 0), -1);  // todavía no vio un ciclo

  const uint32_t on_ms = 6U * 3600U * 1000U;
  CHECK(light.update(cptest::no_time(), on_ms, 30000.0f) == LightEvent::TURNED_ON);
  CHECK(light.update(cptest::no_time(), on_ms + 12U * 3600U * 1000U, 0.0f) == LightEvent::TURNED_OFF);

  const uint32_t next_day_5am = on_ms + day_ms - 3600U * 1000U;
  CHECK_EQ(light.seconds_until_on(cptest::no_time(), next_day_5am), 3600);
  CHECK_EQ(light.seconds_since_off(cptest::no_time(), next_day_5am), 11 * 3600);
}

TEST_CASE("luz sensor: la previsión tolera la vuelta de millis (T22)") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  const uint32_t on_ms = 0xFFFFFFFFU - 1800U * 1000U;  // 30 min antes de que millis dé la vuelta
  light.update(cptest::no_time(), on_ms - 1000U, 0.0f);
  CHECK(light.update(cptest::no_time(), on_ms, 30000.0f) == LightEvent::TURNED_ON);
  const uint32_t later = on_ms + 2U * 3600U * 1000U;  // ya dio la vuelta
  CHECK(later < on_ms);
  CHECK_EQ(light.seconds_since_on(cptest::no_time(), later), 2 * 3600);
  CHECK_EQ(light.seconds_until_on(cptest::no_time(), later), 22 * 3600);
}

TEST_CASE("luz: minutos desde que prendieron, modo horario") {
  Light light;
  light.set_schedule({22 * 60, 10 * 60});  // 22:00-08:00
  CHECK_EQ(light.seconds_since_on(at(1, 0), 0), 3 * 3600);
  CHECK_EQ(light.seconds_since_on(at(9, 0), 0), -1);
  CHECK_EQ(light.seconds_since_off(at(9, 0), 0), 3600);
}

TEST_CASE("luz sensor: tras un lux vencido, la lectura válida prendida emite TURNED_ON") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  CHECK(light.update(cptest::no_time(), 0, 0.0f) == LightEvent::NONE);  // arranque: fija OFF sin evento
  CHECK(light.update(cptest::no_time(), 1000, 20000.0f) == LightEvent::TURNED_ON);
  CHECK(light.update(cptest::no_time(), 2000, NO_LUX) == LightEvent::NONE);  // venció
  CHECK(light.state() == LightState::UNKNOWN);
  CHECK(light.update(cptest::no_time(), 3000, 20000.0f) == LightEvent::TURNED_ON);
  CHECK(light.state() == LightState::ON);
}

TEST_CASE("luz sensor: tras un lux vencido, la lectura válida apagada emite TURNED_OFF") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  CHECK(light.update(cptest::no_time(), 0, 20000.0f) == LightEvent::NONE);  // arranque: fija ON sin evento
  CHECK(light.update(cptest::no_time(), 1000, NO_LUX) == LightEvent::NONE);  // venció
  CHECK(light.update(cptest::no_time(), 2000, 50.0f) == LightEvent::TURNED_OFF);
  CHECK(light.state() == LightState::OFF);
}

TEST_CASE("luz sensor: tras un lux vencido, una lectura entre umbrales fija OFF y emite TURNED_OFF") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  CHECK(light.update(cptest::no_time(), 0, 20000.0f) == LightEvent::NONE);  // arranque: fija ON sin evento
  CHECK(light.update(cptest::no_time(), 1000, NO_LUX) == LightEvent::NONE);  // venció
  // Sin lectura decisiva cae al fallback OFF de entre umbrales; ese fijado ya emite (decisión local, ver reporte).
  CHECK(light.update(cptest::no_time(), 2000, 500.0f) == LightEvent::TURNED_OFF);
  CHECK(light.state() == LightState::OFF);
}

TEST_CASE("luz sensor: sin lectura previa, un lux vencido no cambia el arranque") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  CHECK(light.update(cptest::no_time(), 0, NO_LUX) == LightEvent::NONE);
  CHECK(light.update(cptest::no_time(), 1000, 20000.0f) == LightEvent::NONE);  // primera lectura de la vida
  CHECK(light.state() == LightState::ON);
}

TEST_CASE("luz sensor: cambiar de modo tras un lux vencido fija sin evento") {
  Light light;
  light.set_mode(LightMode::SENSOR);
  light.set_thresholds({1000.0f, 200.0f});
  light.update(cptest::no_time(), 0, 20000.0f);
  light.update(cptest::no_time(), 1000, NO_LUX);
  light.set_mode(LightMode::SCHEDULE);
  light.set_mode(LightMode::SENSOR);
  CHECK(light.update(cptest::no_time(), 2000, 20000.0f) == LightEvent::NONE);
  CHECK(light.state() == LightState::ON);
}

TEST_CASE("luz horario: una hora inválida y luego válida fija sin evento (modo horario sin cambios)") {
  Light light;
  light.set_schedule({6 * 60, 18 * 60});
  CHECK(light.update(at(10, 0), 0, NO_LUX) == LightEvent::NONE);             // ON
  CHECK(light.update(cptest::no_time(), 1000, NO_LUX) == LightEvent::NONE);  // sin hora: completa la franja
  CHECK(light.update(at(3, 0), 2000, NO_LUX) == LightEvent::NONE);           // vuelve la hora: fija OFF sin evento
  CHECK(light.state() == LightState::OFF);
}
