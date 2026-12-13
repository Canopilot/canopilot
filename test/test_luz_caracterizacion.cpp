// Caracterización de la iluminación de la sala: órdenes, causas y estado visible tick a tick.
// Las trazas originales fijan la conducta anterior a separar la iluminación de Room (3782cd8).
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {

constexpr int64_t kEpoch0 = 1757750400LL;

struct Sala {
  cptest::FakeIo io;
  cptest::FakeLog log;
  Room room{&io, nullptr, &log};
  RoomConfig config;
  const std::string power = "cp-potencia/lamparas";
  const std::string dim = "cp-potencia/luces_dim";
  const std::string rele = "cp-potencia/luz_rele";
  bool eco = true;  // el equipo informa lo que se le manda
  // Estado de cada salida en el equipo. Antes de cada tick lo vuelve a informar, como un nodo vivo: si no,
  // la observación vence a los 3 min y la alimentación pasa a «sin dato».
  std::map<std::string, bool> planta;
  std::string traza;
  size_t sent_seen = 0;
  size_t log_seen = 0;
  std::string last_state;

  explicit Sala(bool with_power = true) {
    if (with_power) {
      config.light_power_key = power;
      config.output_sources[power] = {"cp-potencia", "switch/Lamparas"};
    }
    config.output_sources[dim] = {"cp-potencia", "light/Luces"};
    config.output_sources[rele] = {"cp-potencia", "switch/Luz"};
    config.roles["luz"] = {dim, rele};
    config.dimmable_outputs.insert(dim);
    room.configure(config);
    set_pct(55);
    room.set_light_ramp_s(30);
    room.set_light_advance(true, 120);
  }

  void set_pct(int pct) {
    Phase phase = room.phases().active();
    phase.light_pct = pct;
    CHECK(room.phases().upsert(phase));
  }

  void set_schedule(int on_minute, int minutes_on) {
    PhaseTable phases = room.phases();
    Phase active = phases.active();
    active.lights_on_minute = on_minute;
    active.light_minutes = minutes_on;
    CHECK(phases.upsert(active));
    room.set_phases(phases);
  }

  static std::string hora(const WallTime &w) {
    if (!w.valid) return "--:--:--";
    char text[16];
    std::snprintf(text, sizeof(text), "%02d:%02d:%02d", w.sec_of_day / 3600, w.sec_of_day / 60 % 60, w.sec_of_day % 60);
    return text;
  }

  static std::string corto(const std::string &key) {
    const size_t slash = key.find('/');
    return slash == std::string::npos ? key : key.substr(slash + 1);
  }

  static uint32_t ms_of(const WallTime &w) { return static_cast<uint32_t>((w.epoch_s - kEpoch0) * 1000 + 500); }

  void report(const std::string &output, bool on, const WallTime &w, uint32_t ms) {
    this->planta[output] = on;
    this->room.on_device_state(output, on, w, ms);
  }

  void paso(const WallTime &w) { this->paso(w, ms_of(w)); }

  void paso(const WallTime &w, uint32_t ms) {
    for (const auto &entry : this->planta) this->room.on_device_state(entry.first, entry.second, w, ms);
    this->room.tick(w, ms);
    const std::string t = hora(w);
    for (; this->sent_seen < this->io.sent.size(); ++this->sent_seen) {
      const Command &c = this->io.sent[this->sent_seen];
      std::string line = t + " " + corto(c.output) + " ";
      if (c.kind == CommandKind::SWITCH) line += c.on ? "on" : "off";
      else if (c.kind == CommandKind::DIM)
        line += "dim " + std::to_string(static_cast<int>(std::lround(c.level_pct))) + " rampa " +
                std::to_string(c.ramp_ms / 1000);
      else line += "ir " + c.ir_mode;
      this->traza += line + " «" + c.cause + "»\n";
      if (!this->eco) continue;
      if (c.kind == CommandKind::SWITCH) {
        this->report(c.output, c.on, w, ms);
      } else if (c.kind == CommandKind::DIM) {
        OutputReport r;
        r.has_on = true;
        r.on = c.level_pct > 0;
        r.has_level = true;
        r.level = c.level_pct;
        this->planta[c.output] = r.on;
        this->room.on_device_report(c.output, r, w, ms);
      }
    }
    for (; this->log_seen < this->log.records.size(); ++this->log_seen) {
      const LogRecord &r = this->log.records[this->log_seen];
      if (r.kind != LogKind::EVENT) continue;
      if (r.id != "luz" && r.id != "fase" && r.id.rfind("cp-potencia/", 0) != 0) continue;
      this->traza += t + " evento " + corto(r.id) + " " + r.value + " «" + r.cause + "»\n";
    }
    const LightState ls = this->room.light().state();
    std::string state = std::string("luz=") + (ls == LightState::ON ? "on" : ls == LightState::OFF ? "off" : "?");
    state += " nivel=" + std::to_string(this->room.light_level_pct());
    if (this->room.light_level_source() != nullptr) state += "/" + std::string(this->room.light_level_source());
    if (this->room.light_preparing()) state += " preparando";
    if (this->room.light_maintenance()) state += " mantenimiento";
    if (state != this->last_state) {
      this->traza += t + " = " + state + "\n";
      this->last_state = state;
    }
  }

  // Encendida y estable a las 10:00 con todo informado.
  void prendida() {
    this->report(this->power, true, at(9, 59, 58), ms_of(at(9, 59, 58)));
    this->paso(at(10, 0));
    this->paso(at(10, 0, 1));
    this->traza.clear();
  }
};

}  // namespace

TEST_CASE("luz caracterización: amanecer con anticipo, rampa de la placa y fin de franja") {
  Sala s;
  s.report(s.power, false, at(5, 50), Sala::ms_of(at(5, 50)));
  s.report(s.dim, false, at(5, 50), Sala::ms_of(at(5, 50)));
  s.report(s.rele, false, at(5, 50), Sala::ms_of(at(5, 50)));
  s.paso(at(5, 50));
  s.paso(at(5, 57, 59));
  s.paso(at(5, 58));
  s.paso(at(5, 58, 1));
  s.paso(at(6, 0));
  s.paso(at(6, 0, 1));
  s.paso(at(6, 0, 2));
  s.paso(at(23, 59, 59));
  s.paso(at(0, 0, 0, 1));
  s.paso(at(0, 0, 1, 1));
  CHECK_EQ(s.traza, std::string(
      "05:50:00 luces_dim off «luz:horario»\n"
      "05:50:00 luz_rele off «luz:horario»\n"
      "05:50:00 = luz=off nivel=-1\n"
      "05:57:59 lamparas off «luz:horario»\n"
      "05:58:00 lamparas on «preparar luces»\n"
      "05:58:00 = luz=off nivel=-1 preparando\n"
      "05:58:01 = luz=off nivel=-1\n"
      "06:00:00 luces_dim on «luz:horario»\n"
      "06:00:00 luz_rele on «luz:horario»\n"
      "06:00:00 evento luz prendida «horario»\n"
      "06:00:00 = luz=on nivel=55/fase\n"
      "06:00:01 luces_dim dim 55 rampa 30 «fase»\n"
      "00:00:00 luces_dim off «luz:horario»\n"
      "00:00:00 luz_rele off «luz:horario»\n"
      "00:00:00 evento luz apagada «horario»\n"
      "00:00:00 = luz=off nivel=-1\n"));
}

TEST_CASE("luz caracterización: cambio de fase y de nivel de la franja") {
  Sala s;
  s.prendida();
  s.set_pct(70);
  s.paso(at(10, 0, 2));
  CHECK(s.room.set_phase("flora", at(10, 0, 3), Sala::ms_of(at(10, 0, 3))));
  s.paso(at(10, 0, 3));
  s.paso(at(10, 0, 4));
  CHECK(s.room.set_phase("vege", at(10, 0, 5), Sala::ms_of(at(10, 0, 5))));
  s.paso(at(10, 0, 5));
  CHECK(s.room.set_phase("flora", at(19, 0), Sala::ms_of(at(19, 0))));
  s.paso(at(19, 0));
  s.paso(at(19, 0, 1));
  CHECK_EQ(s.traza, std::string(
      "10:00:02 luces_dim dim 70 rampa 30 «fase»\n"
      "10:00:02 = luz=on nivel=70/fase\n"
      "10:00:03 evento fase flora «manual»\n"
      "10:00:03 = luz=on nivel=-1\n"
      "10:00:05 luces_dim dim 70 rampa 30 «fase»\n"
      "10:00:05 evento fase vege «manual»\n"
      "10:00:05 = luz=on nivel=70/fase\n"
      "19:00:00 luces_dim off «luz:horario»\n"
      "19:00:00 luz_rele off «luz:horario»\n"
      "19:00:00 evento fase flora «manual»\n"
      "19:00:00 evento luz apagada «horario»\n"
      "19:00:00 = luz=off nivel=-1\n"));
}

TEST_CASE("luz caracterización: pausa por atajo, nivel por atajo y vuelta") {
  Sala s;
  s.prendida();
  s.room.set_shortcut("pausa", "Pausa", {ShortcutAction{"luz", "off", 0}}, Sala::ms_of(at(10, 0, 2)));
  s.paso(at(10, 0, 2));
  s.paso(at(10, 0, 3));
  s.room.set_shortcut("", "", {}, Sala::ms_of(at(10, 5)));
  s.paso(at(10, 5));
  s.paso(at(10, 5, 1));
  s.room.set_shortcut("bajo", "Bajo", {ShortcutAction{"luz", "level", 30}}, Sala::ms_of(at(10, 10)));
  s.paso(at(10, 10));
  s.paso(at(10, 10, 1));
  s.room.set_shortcut("", "", {}, Sala::ms_of(at(10, 15)));
  s.paso(at(10, 15));
  s.paso(at(10, 15, 1));
  CHECK_EQ(s.traza, std::string(
      "10:00:02 luces_dim off «atajo:pausa»\n"
      "10:00:02 luz_rele off «atajo:pausa»\n"
      "10:00:02 = luz=on nivel=-1\n"
      "10:05:00 luces_dim on «luz:horario»\n"
      "10:05:00 luz_rele on «luz:horario»\n"
      "10:05:00 = luz=on nivel=55/fase\n"
      "10:05:01 luces_dim dim 55 rampa 30 «fase»\n"
      "10:10:00 luces_dim dim 30 rampa 5 «atajo:bajo»\n"
      "10:10:00 = luz=on nivel=30/atajo\n"
      "10:15:00 luces_dim dim 55 rampa 5 «fin de atajo»\n"
      "10:15:00 = luz=on nivel=55/fase\n"
      "10:15:01 luces_dim dim 55 rampa 30 «fase»\n"));
}

TEST_CASE("luz caracterización: atajo on con porcentaje prende de noche al N%") {
  Sala s;
  s.set_schedule(8 * 60, 10 * 60);  // horario de 08:00 a 18:00: de noche está apagado
  // La sala ya informó su estado antes del atajo; sin eso el arranque retiene el dimmer (power_waiting_).
  s.report(s.power, false, at(22, 0), Sala::ms_of(at(22, 0)));
  s.report(s.dim, false, at(22, 0), Sala::ms_of(at(22, 0)));
  s.report(s.rele, false, at(22, 0), Sala::ms_of(at(22, 0)));
  s.paso(at(22, 0));
  s.paso(at(22, 0, 1));
  s.room.set_shortcut("noche", "Noche", {ShortcutAction{"luz", "on", 40}}, Sala::ms_of(at(22, 0, 2)));
  s.paso(at(22, 0, 2));
  s.paso(at(22, 0, 3));
  // El atajo fuerza la salida física; el estado lógico de Light lo sigue dando el horario, como con `on` sin porcentaje.
  CHECK(s.planta[s.dim]);
  CHECK(s.planta[s.rele]);
  CHECK_EQ(s.room.light_level_pct(), 40);
  CHECK(s.traza.find("luces_dim dim 40 rampa 5 «atajo:noche»") != std::string::npos);
}

TEST_CASE("luz caracterización: atajo on con porcentaje no lo pisa el horario ni la fase") {
  Sala s;
  s.set_schedule(8 * 60, 10 * 60);
  s.paso(at(7, 30));
  s.room.set_shortcut("noche", "Noche", {ShortcutAction{"luz", "on", 40}}, Sala::ms_of(at(7, 30, 2)));
  s.paso(at(7, 30, 2));
  s.paso(at(7, 30, 3));
  s.traza.clear();
  // El horario prende a las 08:00 con la fase en 55 %: mientras dura el atajo, ninguno de los dos cambia el nivel.
  s.paso(at(8, 0));
  s.paso(at(8, 0, 1));
  s.paso(at(8, 5));
  CHECK(s.traza.find("dim 55") == std::string::npos);
  CHECK(s.traza.find("«fase»") == std::string::npos);
  CHECK(s.room.light().state() == LightState::ON);
  CHECK_EQ(s.room.light_level_pct(), 40);
}

TEST_CASE("luz caracterización: atajo on con porcentaje termina y la luz vuelve al horario") {
  Sala s;
  s.set_schedule(8 * 60, 10 * 60);
  // Igual que en el caso anterior: la sala informa su estado antes del atajo.
  s.report(s.power, false, at(22, 0), Sala::ms_of(at(22, 0)));
  s.report(s.dim, false, at(22, 0), Sala::ms_of(at(22, 0)));
  s.report(s.rele, false, at(22, 0), Sala::ms_of(at(22, 0)));
  s.paso(at(22, 0));
  s.paso(at(22, 0, 1));
  s.room.set_shortcut("noche", "Noche", {ShortcutAction{"luz", "on", 40}}, Sala::ms_of(at(22, 0, 2)));
  s.paso(at(22, 0, 2));
  s.paso(at(22, 0, 3));
  CHECK(s.planta[s.dim]);
  CHECK(s.planta[s.rele]);
  s.room.set_shortcut("", "", {}, Sala::ms_of(at(22, 5)));
  s.paso(at(22, 5));
  s.paso(at(22, 5, 1));
  // La salida física baja al terminar el atajo: no sólo el estado lógico.
  CHECK(!s.planta[s.dim]);
  CHECK(!s.planta[s.rele]);
  CHECK(s.room.light().state() == LightState::OFF);
  CHECK_EQ(s.room.light_level_pct(), -1);
}

TEST_CASE("luz caracterización: atajo on sin porcentaje sigue igual de noche") {
  Sala s;
  s.set_schedule(8 * 60, 10 * 60);
  s.paso(at(22, 0));
  s.paso(at(22, 0, 1));
  s.traza.clear();
  s.room.set_shortcut("noche", "Noche", {ShortcutAction{"luz", "on", 0}}, Sala::ms_of(at(22, 0, 2)));
  s.paso(at(22, 0, 2));
  s.paso(at(22, 0, 3));
  // Traza del código viejo (capturada antes de editar): sin porcentaje, de noche, sólo sale luz_rele on.
  CHECK_EQ(s.traza, std::string("22:00:02 luz_rele on «atajo:noche»\n"));
}

TEST_CASE("luz caracterización: manual con plazo vence y vuelve al automático") {
  Sala s;
  s.prendida();
  s.room.manual(s.dim, true, Sala::ms_of(at(10, 0, 2)), 10U * 60U * 1000U, "", NAN, 70);
  s.room.manual(s.rele, false, Sala::ms_of(at(10, 0, 2)), 2U * 60U * 1000U);
  s.paso(at(10, 0, 2));
  s.paso(at(10, 0, 3));
  // Estos pasos no escriben: el relé sigue manual a los 30 s y a las 10:02:01, y el dimmer a los 3 min y a
  // las 10:10:01. Pasar el relé a 30 s o el dimmer a 3 min sí escribe, y el CHECK deja de coincidir.
  s.paso(at(10, 0, 32));
  s.paso(at(10, 2, 1));
  s.paso(at(10, 2, 2));
  s.paso(at(10, 2, 3));
  s.paso(at(10, 3, 2));
  s.paso(at(10, 10, 1));
  s.paso(at(10, 10, 2));
  s.paso(at(10, 10, 3));
  CHECK_EQ(s.traza, std::string(
      "10:00:02 luz_rele off «manual»\n"
      "10:00:02 luces_dim dim 70 rampa 5 «manual»\n"
      "10:00:02 = luz=on nivel=70/manual\n"
      "10:02:02 luz_rele on «luz:horario»\n"
      "10:10:02 luces_dim dim 55 rampa 30 «fase»\n"
      "10:10:02 = luz=on nivel=55/fase\n"));
}

TEST_CASE("luz caracterización: soltar el manual vuelve al nivel de la fase o de la regla") {
  Sala s;
  Rule rule;
  rule.id = "tarde";
  rule.trigger.kind = TriggerKind::TIME_OF_DAY;
  rule.trigger.minute_of_day = 10 * 60 + 30;
  Action dim;
  dim.kind = ActionKind::DIM;
  dim.output = s.dim;
  dim.level_pct = 40;
  dim.ramp_ms = 10000;
  rule.actions = {dim};
  s.config.rules = {rule};
  s.room.configure(s.config);
  s.prendida();
  s.room.manual(s.dim, true, Sala::ms_of(at(10, 0, 2)), 0, "", NAN, 70);
  s.paso(at(10, 0, 2));
  s.room.manual_release(s.dim);
  s.paso(at(10, 1));
  // De 10:01 a 10:30 hay 1740 s. La regla de hora sólo dispara con un salto de a lo sumo 900 s y el tick
  // anterior antes del objetivo. 10:15 parte ese cruce; si no, soltar el manual vuelve a la fase y esta
  // traza no ve el 40.
  s.paso(at(10, 15));
  s.paso(at(10, 30));
  s.room.manual(s.dim, true, Sala::ms_of(at(10, 31)), 0, "", NAN, 20);
  s.paso(at(10, 31));
  s.room.manual_release(s.dim);
  s.paso(at(10, 32));
  s.set_pct(65);
  s.paso(at(10, 33));
  CHECK_EQ(s.traza, std::string(
      "10:00:02 luces_dim dim 70 rampa 5 «manual»\n"
      "10:00:02 = luz=on nivel=70/manual\n"
      "10:01:00 luces_dim dim 55 rampa 30 «fase»\n"
      "10:01:00 = luz=on nivel=55/fase\n"
      "10:30:00 luces_dim dim 40 rampa 10 «regla:tarde»\n"
      "10:30:00 = luz=on nivel=40/regla\n"
      "10:31:00 luces_dim dim 20 rampa 5 «manual»\n"
      "10:31:00 = luz=on nivel=20/manual\n"
      "10:32:00 luces_dim dim 40 rampa 30 «regla»\n"
      "10:32:00 = luz=on nivel=40/regla\n"
      "10:33:00 luces_dim dim 65 rampa 30 «fase»\n"
      "10:33:00 = luz=on nivel=65/fase\n"));
}

TEST_CASE("luz caracterización: soltar el relé en manual OFF vuelve a mandar el DIM de fase") {
  Sala s;
  s.prendida();
  s.room.manual(s.rele, false, Sala::ms_of(at(10, 0, 2)), 0);
  s.paso(at(10, 0, 2));
  s.paso(at(10, 0, 3));
  s.room.manual_release(s.rele);
  s.paso(at(10, 0, 4));
  CHECK_EQ(s.traza, std::string(
      "10:00:02 luz_rele off «manual»\n"
      "10:00:04 luz_rele on «luz:horario»\n"
      "10:00:04 luces_dim dim 55 rampa 30 «fase»\n"));
}

TEST_CASE("luz sin hora: termina la franja en curso y no inicia otra") {
  Sala s;
  s.prendida();
  const uint32_t last_valid = UINT32_MAX - 1500;
  s.paso(at(23, 59, 58), last_valid);
  s.traza.clear();
  s.paso(cptest::no_time(), last_valid + 1000);
  s.paso(cptest::no_time(), last_valid + 1999);
  CHECK_EQ(s.traza, std::string());
  CHECK_EQ(s.room.light_level_pct(), 55);
  s.paso(cptest::no_time(), last_valid + 2000);
  const size_t after_cut = s.io.sent.size();
  s.paso(cptest::no_time(), last_valid + 8U * 3600000);
  s.paso(cptest::no_time(), last_valid + 24U * 3600000);
  CHECK_EQ(s.io.sent.size(), after_cut);
  CHECK_EQ(s.traza, std::string(
      "--:--:-- luces_dim off «luz:horario sin hora»\n"
      "--:--:-- luz_rele off «luz:horario sin hora»\n"
      "--:--:-- evento luz apagada «horario»\n"
      "--:--:-- = luz=off nivel=-1\n"));
}

TEST_CASE("luz sin hora: horario nuevo sin franja apaga en el próximo tick") {
  Sala s;
  s.set_schedule(6 * 60, 18 * 60);
  s.prendida();
  const uint32_t lost = Sala::ms_of(at(10, 0, 2));
  s.paso(cptest::no_time(), lost);
  s.set_schedule(6 * 60, 0);
  s.paso(cptest::no_time(), lost + 1000);
  CHECK(!s.planta[s.dim] && !s.planta[s.rele]);
  CHECK(s.traza.find("luz_rele off «luz:horario sin hora»") != std::string::npos);
}

TEST_CASE("luz sin hora: horario nuevo acorta el plazo hasta su apagado") {
  Sala s;
  s.set_schedule(6 * 60, 18 * 60);
  s.prendida();
  const uint32_t lost = Sala::ms_of(at(10, 0, 2));
  s.paso(cptest::no_time(), lost);
  s.set_schedule(6 * 60, 12 * 60);
  s.paso(cptest::no_time(), lost + 1000);
  const int32_t remaining = s.room.light().seconds_until_off(cptest::no_time(), lost + 1000);
  CHECK(remaining > 7 * 3600);
  CHECK(remaining < 8 * 3600);
  s.paso(cptest::no_time(), lost + 8U * 3600000);
  CHECK(!s.planta[s.dim] && !s.planta[s.rele]);
}

TEST_CASE("luz sin hora: horario nuevo más largo no extiende el plazo") {
  Sala s;
  s.set_schedule(6 * 60, 14 * 60);
  s.prendida();
  const uint32_t lost = Sala::ms_of(at(10, 0, 2));
  s.paso(cptest::no_time(), lost);
  s.set_schedule(6 * 60, 18 * 60);
  s.paso(cptest::no_time(), lost + 1000);
  const int32_t remaining = s.room.light().seconds_until_off(cptest::no_time(), lost + 1000);
  CHECK(remaining > 9 * 3600);
  CHECK(remaining < 10 * 3600);
  s.paso(cptest::no_time(), lost + 10U * 3600000);
  CHECK(!s.planta[s.dim] && !s.planta[s.rele]);
}

TEST_CASE("luz sin hora: una orden ON bloqueada dice que falta la hora, no un atajo") {
  Sala s;
  s.prendida();
  const uint32_t lost = Sala::ms_of(at(23, 59, 58));
  s.paso(at(23, 59, 58), lost);
  s.paso(cptest::no_time(), lost + 2000);
  s.paso(cptest::no_time(), lost + 3000);

  Command on;
  on.output = s.rele;
  on.on = true;
  on.cause = "regla:prender";
  const char *reason = nullptr;
  CHECK(!s.room.command_allowed(on, &reason));
  CHECK_EQ(std::string(reason != nullptr ? reason : ""), std::string("orden de luz bloqueada sin hora"));

  Command off = on;
  off.on = false;
  reason = nullptr;
  CHECK(s.room.command_allowed(off, &reason));
  CHECK(reason == nullptr);
}

TEST_CASE("luz sin hora: arranque espera 60 s antes de ordenar OFF") {
  Sala s;
  s.paso(cptest::no_time(), 1000);
  CHECK(s.io.sent.empty());
  s.paso(cptest::no_time(), 60999);
  CHECK(s.io.sent.empty());
  s.paso(cptest::no_time(), 61000);
  for (const auto &output : {s.dim, s.rele}) {
    const auto commands = s.io.to(output);
    CHECK_EQ(commands.size(), 1U);
    for (const auto &cmd : commands) CHECK(cmd.kind == CommandKind::SWITCH && !cmd.on);
  }
  CHECK(s.io.to(s.power).empty());
  CHECK_EQ(s.room.light_level_pct(), -1);
}

TEST_CASE("luz sin hora: una hora confiable en 30 s prende dentro de la franja") {
  Sala s;
  s.paso(cptest::no_time(), 1000);
  CHECK(s.io.sent.empty());
  const WallTime trusted = at(10, 0);
  s.report(s.power, true, trusted, 31000);
  s.paso(trusted, 31000);
  CHECK(s.planta[s.dim]);
  CHECK(s.planta[s.rele]);
  CHECK(s.traza.find("horario sin hora") == std::string::npos);
}

TEST_CASE("luz sin hora: una hora estimada al arrancar tiene la misma gracia") {
  Sala s;
  WallTime estimated = at(10, 0);
  estimated.est = true;
  s.report(s.power, true, estimated, 1000);
  s.paso(estimated, 1000);
  CHECK(s.io.sent.empty());
  s.paso(estimated, 60999);
  CHECK(s.io.sent.empty());
  s.paso(estimated, 61000);
  for (const auto &output : {s.dim, s.rele}) {
    const auto commands = s.io.to(output);
    CHECK_EQ(commands.size(), 1U);
    for (const auto &cmd : commands) CHECK(cmd.kind == CommandKind::SWITCH && !cmd.on);
  }
  CHECK_EQ(s.room.light_level_pct(), -1);
}

TEST_CASE("luz sin hora: OFF manual sigue saliendo durante la gracia") {
  Sala s;
  s.paso(cptest::no_time(), 1000);
  CHECK(s.io.sent.empty());
  s.room.manual(s.rele, false, 2000, 0);
  s.paso(cptest::no_time(), 2000);
  const auto commands = s.io.to(s.rele);
  CHECK_EQ(commands.size(), 1U);
  CHECK(commands[0].kind == CommandKind::SWITCH && !commands[0].on);
  CHECK_EQ(commands[0].cause, std::string("manual"));
}

TEST_CASE("luz sin hora: salidas ya prendidas al arrancar quedan como están durante la gracia") {
  Sala s;
  s.planta[s.dim] = true;
  s.planta[s.rele] = true;
  s.paso(cptest::no_time(), 1000);
  s.paso(cptest::no_time(), 30000);
  s.paso(cptest::no_time(), 60999);
  CHECK(s.io.sent.empty());
  CHECK(s.planta[s.dim] && s.planta[s.rele]);
  CHECK(s.room.light().boot_time_grace());
  CHECK(s.room.light().state() == LightState::UNKNOWN);
  s.paso(cptest::no_time(), 61000);
  CHECK(!s.room.light().boot_time_grace());
  for (const auto &output : {s.dim, s.rele}) {
    const auto commands = s.io.to(output);
    CHECK_EQ(commands.size(), 1U);
    CHECK(commands[0].kind == CommandKind::SWITCH && !commands[0].on);
    CHECK_EQ(commands[0].cause, std::string("luz:horario sin hora"));
  }
  CHECK(s.room.light().state() == LightState::OFF);
}

TEST_CASE("luz sin hora: durante la gracia el ON manual y el de regla siguen bloqueados") {
  Sala s;
  s.paso(cptest::no_time(), 1000);
  const char *why = s.room.manual(s.rele, true, 2000, 0);
  CHECK_EQ(std::string(why != nullptr ? why : ""), std::string("orden de luz bloqueada sin hora"));
  Command on;
  on.output = s.dim;
  on.on = true;
  on.cause = "regla:prender";
  const char *reason = nullptr;
  CHECK(!s.room.command_allowed(on, &reason));
  CHECK_EQ(std::string(reason != nullptr ? reason : ""), std::string("orden de luz bloqueada sin hora"));
  Command off = on;
  off.on = false;
  CHECK(s.room.command_allowed(off, &reason));
  s.paso(cptest::no_time(), 2000);
  CHECK(s.io.sent.empty());
}

TEST_CASE("luz sin hora: durante la gracia una regla ON no sale por el despacho") {
  for (const uint32_t duration_ms : {0U, 600000U}) {
    Sala s;
    Rule rule;
    rule.id = "prender";
    rule.trigger.kind = TriggerKind::INTERVAL;
    rule.trigger.every_ms = 1000;
    for (const std::string &output : {s.rele, s.dim}) {
      Action action;
      action.kind = ActionKind::SWITCH;
      action.output = output;
      action.on = true;
      action.duration_ms = duration_ms;
      rule.actions.push_back(action);
    }
    s.room.rules().set_rules({rule});
    for (uint32_t t = 1000; t <= 60000; t += 1000) s.paso(cptest::no_time(), t);
    for (const auto &output : {s.dim, s.rele})
      for (const auto &cmd : s.io.to(output)) CHECK(!cmd.on);
    CHECK(!s.planta[s.dim] && !s.planta[s.rele]);
    // La regla sí corre: con hora confiable dentro de la franja, su ON sale.
    const WallTime trusted = at(10, 0);
    s.paso(trusted, 61000);
    bool on_sent = false;
    for (const auto &cmd : s.io.to(s.rele)) on_sent = on_sent || cmd.on;
    CHECK(on_sent);
  }
}

TEST_CASE("luz sin hora: la gracia vencida no vuelve cuando millis() da la vuelta") {
  Sala s;
  s.paso(cptest::no_time(), 1000);
  s.paso(cptest::no_time(), 61000);
  CHECK(!s.room.light().boot_time_grace());
  const size_t sent = s.io.sent.size();
  s.paso(cptest::no_time(), 30000);  // 49,7 días después el contador vuelve a pasar por acá
  CHECK(!s.room.light().boot_time_grace());
  for (size_t i = sent; i < s.io.sent.size(); ++i) CHECK(!s.io.sent[i].on);
}

TEST_CASE("luz sin hora: perder la hora después de tenerla no usa la gracia") {
  Sala s;
  s.prendida();
  CHECK(!s.room.light().boot_time_grace());
  const uint32_t lost = Sala::ms_of(at(10, 0, 3));
  s.paso(cptest::no_time(), lost);
  CHECK(!s.room.light().boot_time_grace());
  CHECK(s.room.light().waiting_for_time());
}

TEST_CASE("luz sin hora: la fase continua corta porque no tiene fin de franja") {
  Sala s;
  PhaseTable phases = s.room.phases();
  Phase active = phases.active();
  active.light_minutes = 24 * 60;
  CHECK(phases.upsert(active));
  s.room.set_phases(phases);
  s.prendida();
  CHECK(s.planta[s.dim] && s.planta[s.rele]);
  const uint32_t lost = Sala::ms_of(at(10, 0, 2));
  s.paso(cptest::no_time(), lost);
  const size_t after_cut = s.io.sent.size();
  s.paso(cptest::no_time(), lost + 24U * 3600000);
  CHECK(!s.planta[s.dim] && !s.planta[s.rele]);
  CHECK_EQ(s.io.sent.size(), after_cut);
  CHECK_EQ(s.traza, std::string(
      "--:--:-- luces_dim off «luz:horario sin hora»\n"
      "--:--:-- luz_rele off «luz:horario sin hora»\n"
      "--:--:-- evento luz apagada «horario»\n"
      "--:--:-- = luz=off nivel=-1\n"));
}

TEST_CASE("luz sin hora: un corte durante la franja no permite volver a prender") {
  Sala s;
  s.prendida();
  const uint32_t lost = Sala::ms_of(at(10, 0, 2));
  s.room.manual(s.rele, false, lost);
  s.paso(cptest::no_time(), lost);
  CHECK(!s.planta[s.rele]);
  s.room.manual(s.rele, true, lost + 1000);
  s.paso(cptest::no_time(), lost + 1000);
  CHECK(!s.planta[s.rele]);
  s.paso(at(2, 0, 0, 1));
  CHECK(!s.planta[s.rele]);
  CHECK(s.room.arbiter().resolve(s.rele).owner != Owner::MANUAL ||
        !s.room.arbiter().resolve(s.rele).on);
}

TEST_CASE("luz sin hora: las reglas ven la franja y cruzan el apagado una sola vez") {
  Sala s;
  Rule during, before, off, after;
  during.id = "durante";
  during.trigger.kind = TriggerKind::INTERVAL;
  during.trigger.every_ms = 1000;
  during.conditions.push_back(Condition{});
  before.id = "antes";
  before.trigger.kind = TriggerKind::LIGHT;
  before.trigger.light_on = false;
  before.trigger.offset_min = -1;
  off = before;
  off.id = "apagado";
  off.trigger.offset_min = 0;
  after = off;
  after.id = "despues";
  after.trigger.offset_min = 1;
  for (Rule *rule : {&during, &before, &off, &after}) {
    Action action;
    action.kind = ActionKind::NOTIFY;
    action.text = rule->id;
    rule->actions.push_back(action);
  }
  s.room.rules().set_rules({during, before, off, after});
  s.prendida();
  s.paso(at(23, 58, 58));
  s.paso(at(23, 58, 59));
  const uint32_t lost = Sala::ms_of(at(23, 59));
  const auto count = [&s](const std::string &id) {
    size_t total = 0;
    for (const auto &r : s.log.records) if (r.kind == LogKind::EVENT && r.cause == "regla:" + id) ++total;
    return total;
  };
  const size_t during_before = count("durante");
  s.paso(cptest::no_time(), lost);
  CHECK_EQ(count("durante"), during_before + 1);
  CHECK_EQ(count("antes"), 1U);
  CHECK_EQ(count("apagado"), 0U);
  s.paso(cptest::no_time(), lost + 60000);
  CHECK_EQ(count("durante"), during_before + 1);
  CHECK_EQ(count("apagado"), 1U);
  s.paso(cptest::no_time(), lost + 119000);
  s.paso(cptest::no_time(), lost + 120000);
  CHECK_EQ(count("despues"), 1U);
  s.paso(at(0, 1, 1, 1));
  CHECK_EQ(count("apagado"), 1U);
  CHECK_EQ(count("despues"), 1U);
}

TEST_CASE("luz sin hora: al volver de dia reenvia el DIM de fase despues del ON") {
  Sala s;
  s.prendida();
  s.paso(at(23, 59, 59));
  s.paso(cptest::no_time(), Sala::ms_of(at(0, 0, 0, 1)));
  CHECK(!s.planta[s.dim]);
  s.traza.clear();
  s.paso(at(10, 1, 11, 1));
  s.paso(at(10, 1, 12, 1));
  CHECK_EQ(s.traza, std::string(
      "10:01:11 luces_dim on «luz:horario»\n"
      "10:01:11 luz_rele on «luz:horario»\n"
      "10:01:11 = luz=on nivel=55/fase\n"
      "10:01:12 luces_dim dim 55 rampa 30 «fase»\n"));
}

TEST_CASE("luz caracterización: reinicio de día con lámparas prendidas y de noche") {
  {
    Sala s;
    s.report(s.power, true, at(10, 0), 1000);
    s.report(s.dim, true, at(10, 0), 1000);
    s.report(s.rele, true, at(10, 0), 1000);
    s.paso(at(10, 0), 1000);
    s.paso(at(10, 0, 1), 2000);
    CHECK_EQ(s.traza, std::string(
        "10:00:00 luces_dim on «luz:horario»\n"
        "10:00:00 luz_rele on «luz:horario»\n"
        "10:00:00 lamparas on «preparar luces»\n"
        "10:00:00 luces_dim dim 55 rampa 30 «fase»\n"
        "10:00:00 = luz=on nivel=55/fase\n"));
  }
  {
    Sala s;
    s.report(s.power, true, at(2, 0), 1000);
    s.report(s.dim, true, at(2, 0), 1000);
    s.report(s.rele, true, at(2, 0), 1000);
    s.paso(at(2, 0), 1000);
    s.paso(at(2, 0, 1), 2000);
    s.paso(at(2, 0, 7), 8000);
    CHECK_EQ(s.traza, std::string(
        "02:00:00 luces_dim off «luz:horario»\n"
        "02:00:00 luz_rele off «luz:horario»\n"
        "02:00:00 = luz=off nivel=-1\n"));
  }
  {
    Sala s;
    s.paso(at(10, 0), 1000);
    s.paso(at(10, 0, 59), 60000);
    s.paso(at(10, 1), 61000);
    s.paso(at(10, 1, 1), 62000);
    CHECK_EQ(s.traza, std::string(
        "10:00:00 luz_rele on «luz:horario»\n"
        "10:00:00 = luz=on nivel=-1\n"
        "10:01:00 luces_dim off «Preparando luces»\n"
        "10:01:00 lamparas on «preparar luces»\n"
        "10:01:00 = luz=on nivel=-1 preparando\n"
        "10:01:01 luces_dim on «luz:horario»\n"
        "10:01:01 = luz=on nivel=55/fase\n"));
  }
}

TEST_CASE("luz caracterización: mantenimiento corta y reanudar vuelve a preparar") {
  Sala s;
  s.prendida();
  s.room.set_light_maintenance(true);
  s.paso(at(10, 0, 2));
  s.paso(at(10, 0, 3));
  s.room.set_light_maintenance(false);
  s.paso(at(10, 5));
  s.paso(at(10, 5, 1));
  s.paso(at(10, 5, 2));
  CHECK_EQ(s.traza, std::string(
      "10:00:02 luces_dim off «Alimentación cortada (mantenimiento) · Reanudar»\n"
      "10:00:02 luz_rele off «Alimentación cortada (mantenimiento)»\n"
      "10:00:02 lamparas off «Alimentación cortada (mantenimiento)»\n"
      "10:00:02 = luz=on nivel=-1 mantenimiento\n"
      "10:05:00 luces_dim off «Preparando luces»\n"
      "10:05:00 luz_rele on «luz:horario»\n"
      "10:05:00 lamparas on «preparar luces»\n"
      "10:05:00 = luz=on nivel=-1 preparando\n"
      "10:05:01 luces_dim on «luz:horario»\n"
      "10:05:01 = luz=on nivel=55/fase\n"
      "10:05:02 luces_dim dim 55 rampa 30 «fase»\n"));
}

TEST_CASE("luz caracterización: sin alimentación, el horario manda directo al dimmer") {
  Sala s(false);
  s.paso(at(5, 59, 59));
  s.paso(at(6, 0));
  s.paso(at(6, 0, 1));
  s.paso(at(0, 0, 0, 1));
  CHECK_EQ(s.traza, std::string(
      "05:59:59 luces_dim off «luz:horario»\n"
      "05:59:59 luz_rele off «luz:horario»\n"
      "05:59:59 = luz=off nivel=-1\n"
      "06:00:00 luces_dim on «luz:horario»\n"
      "06:00:00 luz_rele on «luz:horario»\n"
      "06:00:00 evento luz prendida «horario»\n"
      "06:00:00 = luz=on nivel=55/fase\n"
      "06:00:01 luces_dim dim 55 rampa 30 «fase»\n"
      "00:00:00 luces_dim off «luz:horario»\n"
      "00:00:00 luz_rele off «luz:horario»\n"
      "00:00:00 evento luz apagada «horario»\n"
      "00:00:00 = luz=off nivel=-1\n"));
}

TEST_CASE("luz caracterización: luz por sensor no reclama y cuenta el día de rampa por el lux") {
  Sala s(false);
  s.config.light_mode = LightMode::SENSOR;
  s.config.light_sensor_key = "clima/lux";
  s.room.configure(s.config);
  Phase phase = s.room.phases().active();
  phase.started_on = "1970-01-01";  // día 0 de cptest::at
  CHECK(s.room.phases().upsert(phase));
  const auto ramp = [&](const WallTime &w) {
    s.traza += Sala::hora(w) + " dia de rampa " + std::to_string(s.room.ramp_day(s.room.phases().active(), w)) + "\n";
  };
  s.room.on_sensor("clima/lux", 5, Sala::ms_of(at(5, 0)));
  s.paso(at(5, 0));
  ramp(at(5, 0));
  s.room.on_sensor("clima/lux", 2000, Sala::ms_of(at(6, 0)));
  s.paso(at(6, 0));
  ramp(at(6, 0));
  s.room.on_sensor("clima/lux", 500, Sala::ms_of(at(12, 0)));
  s.paso(at(12, 0));
  s.room.on_sensor("clima/lux", 50, Sala::ms_of(at(18, 0)));
  s.paso(at(18, 0));
  s.room.on_sensor("clima/lux", 1500, Sala::ms_of(at(6, 0, 0, 1)));
  s.paso(at(6, 0, 0, 1));
  ramp(at(6, 0, 0, 1));
  CHECK_EQ(s.traza, std::string(
      "05:00:00 = luz=off nivel=-1\n"
      "05:00:00 dia de rampa 0\n"
      "06:00:00 evento luz prendida «sensor»\n"
      "06:00:00 = luz=on nivel=-1\n"
      "06:00:00 dia de rampa 0\n"
      "18:00:00 evento luz apagada «sensor»\n"
      "18:00:00 = luz=off nivel=-1\n"
      "06:00:00 evento luz prendida «sensor»\n"
      "06:00:00 = luz=on nivel=-1\n"
      "06:00:00 dia de rampa 1\n"));
}

TEST_CASE("nivel temporal respeta la noche y vuelve al nivel guardado al cambiar de fase") {
  Sala s(false);
  PhaseTable phases = s.room.phases();
  Phase next = phases.active();
  next.name = "temporal-siguiente";
  next.light_pct = 70;
  CHECK(phases.upsert(next));
  s.room.set_phases(phases);

  s.paso(at(5, 55));
  s.traza.clear();
  s.room.set_phase_light_override(38);
  s.paso(at(5, 56));
  CHECK(s.traza.empty());
  CHECK_EQ(s.room.phases().active().light_pct, 55);
  s.paso(at(6, 0));
  s.paso(at(6, 0, 1));
  CHECK(s.traza.find("luces_dim dim 38 rampa 30 «temporal»") != std::string::npos);
  s.room.set_phase_light_override(-1);
  s.paso(at(6, 1));
  CHECK_EQ(s.room.light_level_pct(), 55);
  s.room.set_phase_light_override(38);
  s.paso(at(6, 2));
  CHECK_EQ(s.room.light_level_pct(), 38);
  CHECK(s.room.set_phase(next.name, at(6, 3), Sala::ms_of(at(6, 3))));
  s.paso(at(6, 3));
  CHECK_EQ(s.room.phase_light_override(), -1);
  CHECK_EQ(s.room.light_level_pct(), 70);
}
