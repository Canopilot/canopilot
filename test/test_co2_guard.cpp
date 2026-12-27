// Guardián del CO2 (co2_guard.h) en una sala simulada: cada falla se reproduce con un modelo simple del aire.
// Escala de la instalación de referencia: 42 m³ y un regulador de 2 L/min = 0,8 ppm/s con la válvula abierta.
// Todos los bloqueos se sueltan solos cuando la causa desaparece.
#include <ArduinoJson.h>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <string>

#include "harness.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;
using namespace cptest;

namespace {

const char *kValve = "gas/valve";

RoomConfig guard_room(uint32_t pulse_ms) {
  RoomConfig c;
  c.light_mode = LightMode::SENSOR;
  c.light_sensor_key = "luz1/lux";
  c.roles = {{"co2_valvula", {kValve}}};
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

// El aire de la sala y lo que puede salir mal.
struct Air {
  double ppm{800.0};
  double flow{0.8};  // ppm/s con la válvula abierta
  double leak{0.00005};  // fracción por segundo hacia el aire de afuera
  double person{0.0};  // ppm/s que suma la gente adentro
  bool stuck{false};  // válvula pegada abierta
  bool empty{false};  // garrafa vacía o llave cerrada
  bool frozen{false};  // el sensor repite frozen_ppm
  double frozen_ppm{900.0};
  double noise{0.0};  // amplitud del ruido del sensor (determinístico)
  double lux{5000.0};
  // Lectura a mano (sensor mojado, pico de un pulso cerca del sensor). Devuelve false para usar la normal.
  std::function<bool(int64_t, bool, double &)> override_reading;
};

struct GuardSim {
  Sim sim;
  Air air;
  explicit GuardSim(uint32_t pulse_ms = 20000) {
    sim.room.configure(guard_room(pulse_ms));
    sim.each_second = [this](Sim &s) {
      const auto commands = s.io.to(kValve);
      const bool open = this->air.stuck || (!commands.empty() && commands.back().on);
      this->air.ppm += (open && !this->air.empty ? this->air.flow : 0.0) + this->air.person -
                       this->air.leak * (this->air.ppm - 420.0);
      if (s.s % 5 == 0) {
        double reading =
            this->air.frozen ? this->air.frozen_ppm : std::round(this->air.ppm + this->air.noise * std::sin(s.s * 0.7));
        if (this->air.override_reading) this->air.override_reading(s.s, open, reading);
        s.room.on_sensor("gas/co2", static_cast<float>(reading), s.ms(), s.wall());
        s.room.on_sensor("luz1/lux", static_cast<float>(this->air.lux), s.ms(), s.wall());
      }
    };
  }
  // Arranca a las 10:00 en la primera corrida, después de que el test preparó el aire.
  void run(int64_t until) {
    if (!this->started) {
      this->started = true;
      this->sim.start_at(10 * H);
    }
    this->sim.run_until(until);
  }
  bool started{false};
  const Co2Guard &guard() const {
    return this->sim.room.co2_guard();
  }
  int valve_ons_between(int64_t from, int64_t to) const {
    int n = 0;
    for (const auto &rec : this->sim.log.records)
      if (rec.kind == LogKind::ACTION && rec.id == kValve && rec.value == "on" && rec.ms / 1000U >= from &&
          rec.ms / 1000U <= to)
        n++;
    return n;
  }
  bool notified(const std::string &part) const {
    for (const auto &t : this->sim.notifier.texts)
      if (t.find(part) != std::string::npos) return true;
    return false;
  }
  // Segundo del n-ésimo bloqueo o desbloqueo de ese tipo; -1 si no hubo.
  int64_t event_at(const char *id, Co2Block block, int nth = 0) const {
    int seen = 0;
    for (const auto &rec : this->sim.log.records)
      if (rec.kind == LogKind::EVENT && rec.id == id && rec.value == to_string(block) && seen++ == nth)
        return static_cast<int64_t>(rec.ms / 1000U);
    return -1;
  }
};

}  // namespace

TEST_CASE("guardián CO2: una sala que anda bien no bloquea ni avisa en 3 h") {
  GuardSim g;
  g.air.noise = 3.0;
  g.run(13 * H);
  CHECK(!g.guard().blocked());
  CHECK(!g.guard().weak());
  CHECK(g.air.ppm > 1100.0);  // el controlador llegó cerca del objetivo
}

TEST_CASE("guardián CO2: con la válvula pegada bloquea en minutos y se suelta cuando deja de subir") {
  GuardSim g;
  g.air.noise = 3.0;
  g.run(10 * H + 30 * M);
  g.air.stuck = true;
  const int64_t stuck_at = g.sim.s;
  g.run(11 * H);
  const int64_t blocked = g.event_at("co2-bloqueo", Co2Block::RISES_CLOSED);
  CHECK(blocked > 0);
  CHECK(blocked - stuck_at < 20 * M);  // a 48 ppm/min se ve en cuanto termina la mezcla
  CHECK(g.guard().has(Co2Block::RISES_CLOSED));
  CHECK_EQ(g.valve_ons_between(blocked + 1, g.sim.s), 0);
  CHECK(g.notified("sube con la válvula cerrada"));
  g.sim.room.manual(kValve, true, g.sim.ms(), 60000);  // un manual tampoco abre el gas bloqueado
  g.run(g.sim.s + 10);
  CHECK_EQ(g.valve_ons_between(blocked + 1, g.sim.s), 0);
  // Cerraron la llave y ventilaron: deja de subir y se suelta solo, sin botón.
  g.air.stuck = false;
  g.air.ppm = 900.0;
  const int64_t fixed_at = g.sim.s;
  g.run(12 * H);
  const int64_t released = g.event_at("co2-desbloqueo", Co2Block::RISES_CLOSED);
  CHECK(released > fixed_at);
  CHECK(released - fixed_at < 15 * M);
  CHECK(!g.guard().blocked());
  CHECK(g.notified("dejó de subir"));
  CHECK(g.valve_ons_between(released, g.sim.s) > 0);  // vuelve a dosificar
}

TEST_CASE("guardián CO2: una persona respirando en la sala no bloquea") {
  GuardSim g;
  g.air.ppm = 1250.0;  // sobre el objetivo: la válvula no pulsa
  g.air.person = 0.17;  // ~10 ppm/min: una persona cerca del sensor en una sala chica
  g.run(10 * H + 25 * M);
  CHECK(!g.guard().has(Co2Block::RISES_CLOSED));
}

TEST_CASE("guardián CO2: noche de 900 a 2800 ppm y caída rápida al amanecer vuelve a dosificar") {
  for (const int64_t night : {45 * M, 8 * H}) {
    GuardSim g;
    g.air.leak = 0;
    g.air.lux = 0;
    g.air.ppm = 900;
    // Noche entera y perfil comprimido por encima del umbral de subida diurno.
    g.air.person = 1900.0 / night;
    g.run(10 * H + night);
    CHECK(std::fabs(g.air.ppm - 2800) < 2);
    CHECK(g.guard().has(Co2Block::HIGH));
    CHECK(!g.guard().has(Co2Block::RISES_CLOSED));
    CHECK(!g.notified("sube con la válvula cerrada"));
    CHECK_EQ(g.valve_ons_between(10 * H, g.sim.s), 0);
    g.air.lux = 5000;
    g.air.person = -10;  // 600 ppm/min: caída rápida real, sin saltos de sensor.
    g.run(g.sim.s + 60);
    CHECK(g.guard().has(Co2Block::HIGH));
    g.run(g.sim.s + 45);
    CHECK(!g.guard().blocked());
    g.run(g.sim.s + 70);
    g.air.person = 0;
    g.air.noise = 3;
    CHECK(g.valve_ons_between(10 * H + night, g.sim.s) > 0);
    CHECK(!g.guard().blocked());
  }
}

TEST_CASE("guardián CO2: arranque diurno en 2800 ppm se suelta al bajar") {
  GuardSim g;
  g.air.ppm = 2800;
  g.air.leak = 0;
  g.air.person = -5;
  g.run(10 * H + M);
  CHECK(g.guard().has(Co2Block::HIGH));
  g.run(10 * H + 6 * M);
  CHECK(!g.guard().blocked());
  CHECK(g.valve_ons_between(10 * H, g.sim.s) > 0);
}

TEST_CASE("guardián CO2: de noche el umbral de subida es el doble; una válvula pegada igual bloquea") {
  // Día: 30 ppm/min; noche: 60. 50 ppm/min bloquea de día y no de noche; 100 bloquea también de noche.
  for (const bool lights : {true, false}) {
    for (const float per_min : {50.0f, 100.0f}) {
      Co2Guard guard;
      Co2GuardConfig config;
      config.settle_ms = 0;
      guard.set_config(config);
      Co2GuardInput in;
      in.have_ppm = true;
      in.lights_on = lights;
      in.ppm = 1000;
      guard.step(in);
      for (int minute = 1; minute <= 3; ++minute) {
        in.now_ms += 60000;
        in.ppm += per_min;
        guard.step(in);
      }
      CHECK_EQ(guard.has(Co2Block::RISES_CLOSED), lights || per_min > 60.0f);
    }
  }
}

namespace {
// Cierre de válvula en 1000 ms, mezcla de 120 s sin lecturas que cuenten. Las lecturas van a +120 s (fin de la mezcla).
void cerrar_con_mezcla(Co2Guard &guard, Co2GuardInput &in) {
  in.lights_on = true;
  in.mix_wait_ms = 120000;
  in.valve_open = true;
  in.have_ppm = false;
  in.now_ms = 0;
  guard.step(in);
  in.valve_open = false;
  in.now_ms = 1000;
  guard.step(in);
}
void lectura(Co2Guard &guard, Co2GuardInput &in, uint32_t now_ms, float ppm) {
  in.now_ms = now_ms;
  in.have_ppm = true;
  in.ppm = ppm;
  guard.step(in);
}
}  // namespace

TEST_CASE("guardián CO2: serie 808/1015/1346 con la válvula cerrada bloquea a +240 s, no a +180 s") {
  // Predicción: en el código viejo no bloquea a +240 s (el settle corre hasta +240 s y el de subida pide 3 ventanas).
  // Serie real: cierre a las 12:00:43; 808 ppm a +120 s, 1015 a +180 s, 1346 a +240 s. Dos ventanas de 207 y 331 ppm/min.
  Co2Guard guard;
  Co2GuardInput in;
  cerrar_con_mezcla(guard, in);
  lectura(guard, in, 121000, 808.0f);
  lectura(guard, in, 181000, 1015.0f);
  CHECK(!guard.has(Co2Block::RISES_CLOSED));
  lectura(guard, in, 241000, 1346.0f);
  CHECK(guard.has(Co2Block::RISES_CLOSED));
}

TEST_CASE("guardián CO2: subida de 60 ppm/min con la válvula cerrada no entra por el disparo rápido") {
  // Predicción: no bloquea a +240 s, en el código viejo y en el nuevo (60 < 3 x 30 ppm/min en las dos ventanas).
  Co2Guard guard;
  Co2GuardInput in;
  cerrar_con_mezcla(guard, in);
  lectura(guard, in, 121000, 808.0f);
  lectura(guard, in, 181000, 868.0f);
  lectura(guard, in, 241000, 928.0f);
  CHECK(!guard.has(Co2Block::RISES_CLOSED));
}

TEST_CASE("guardián CO2: un manual de 3 min con la válvula abierta no bloquea") {
  GuardSim g;
  g.air.ppm = 1250.0;
  g.run(10 * H + 5 * M);
  g.sim.room.manual(kValve, true, g.sim.ms(), 3 * 60000);
  g.run(10 * H + 9 * M);
  CHECK(g.air.ppm > 1300.0);  // el manual sí metió gas
  g.run(11 * H);
  CHECK(!g.guard().blocked());
}

TEST_CASE("guardián CO2: un sensor que repite el mismo número bloquea, y se suelta cuando se mueve") {
  GuardSim g;
  g.air.frozen = true;  // marca 900 siempre: el controlador pediría CO2 para siempre
  g.run(10 * H + 20 * M);
  const int64_t blocked = g.event_at("co2-bloqueo", Co2Block::FROZEN);
  CHECK(blocked > 0);
  CHECK(blocked - 10 * H <= 6 * M);
  CHECK_EQ(g.valve_ons_between(blocked + 1, g.sim.s), 0);
  CHECK(g.notified("repite exactamente el mismo número"));
  g.air.frozen = false;  // el sensor volvió
  g.air.ppm = 900.0;
  g.air.noise = 3.0;
  const int64_t back_at = g.sim.s;
  g.run(11 * H);
  const int64_t released = g.event_at("co2-desbloqueo", Co2Block::FROZEN);
  CHECK(released > back_at);
  CHECK(released - back_at < 3 * M);
  CHECK(!g.guard().blocked());
  CHECK(g.valve_ons_between(released, g.sim.s) > 0);
}

TEST_CASE("guardián CO2: un sensor roto que alterna dos números seguidos no se suelta") {
  GuardSim g;
  g.air.frozen = true;
  g.run(10 * H + 10 * M);
  CHECK(g.guard().has(Co2Block::FROZEN));
  g.air.override_reading = [](int64_t s, bool, double &r) {
    r = (s / 5) % 2 ? 901.0 : 900.0;
    return true;
  };
  g.run(10 * H + 30 * M);
  CHECK(g.guard().has(Co2Block::FROZEN));  // cambia, pero no abre rango: sigue trabado
}

TEST_CASE("guardián CO2: con la garrafa vacía avisa que no sube y sigue pudiendo dosificar") {
  GuardSim g;
  g.air.empty = true;
  g.air.ppm = 1120.0;  // cerca del objetivo: avisa sólo porque los pulsos no lo suben
  g.air.leak = 0.0;
  g.air.noise = 3.0;  // un sensor vivo se mueve aunque no entre gas
  g.run(11 * H + 15 * M);
  CHECK(!g.guard().blocked());
  CHECK(g.guard().weak());
  CHECK(g.notified("no sube con los pulsos"));
  CHECK(g.valve_ons_between(11 * H, 11 * H + 15 * M) > 0);  // no se pierde rendimiento: sigue pulsando
  g.air.empty = false;  // cambiaron la garrafa: avisa y vuelve solo
  g.run(11 * H + 40 * M);
  CHECK(!g.guard().weak());
}

// Sala real, 18-12: con la garrafa vacía el CO2 cayó de 1200 a 390 en dos horas y no hubo aviso, porque el ruido del
// sensor sube 20 ppm sobre el mínimo y reiniciaba la ventana.
TEST_CASE("guardián CO2: con la garrafa vacía avisa aunque el ruido del sensor suba más que el umbral") {
  GuardSim g;
  g.air.empty = true;
  g.air.ppm = 700.0;
  g.air.noise = 18.0;  // 36 ppm de punta a punta
  g.run(10 * H + 50 * M);
  CHECK(!g.guard().weak());
  g.run(11 * H + 15 * M);
  CHECK(g.guard().weak());
  CHECK(g.notified("ppm bajo su objetivo hace más de 1 h con la válvula pidiendo"));
  CHECK(!g.guard().blocked());  // sólo avisa
  // Garrafa nueva: sube y se cierra.
  g.air.empty = false;
  g.run(12 * H + 15 * M);
  CHECK(!g.guard().weak());
}

// Las plantas bajan el CO2 por debajo del aire de afuera: con la válvula pulsando, no hace falta esperar la hora.
TEST_CASE("guardián CO2: garrafa vacía, bajo 400 ppm con la válvula pulsando avisa sin esperar la hora") {
  GuardSim g;
  g.air.empty = true;
  g.air.ppm = 420.0;
  g.air.leak = 0.0;
  g.air.person = -0.03;  // lo que consumen las plantas: 1,8 ppm/min
  g.air.noise = 3.0;
  g.run(10 * H + 5 * M);
  CHECK(!g.guard().weak());  // todavía arriba de 400
  g.run(10 * H + 20 * M);
  CHECK(g.air.ppm < 395.0);
  CHECK(g.guard().weak());
  CHECK(g.notified(" ppm con la válvula pulsando: ¿garrafa vacía o llave cerrada?"));
  CHECK(!g.guard().blocked());  // sólo avisa
  CHECK(g.valve_ons_between(10 * H + 15 * M, g.sim.s) > 0);
  // Pasada la hora también se cumple «bajo su objetivo»: sigue siendo el mismo aviso.
  g.air.person = -0.001;
  g.run(11 * H + 15 * M);
  int avisos = 0;
  for (const auto &t : g.sim.notifier.texts)
    avisos += t.find("garrafa") != std::string::npos && t.find("Sigue") == std::string::npos ? 1 : 0;
  CHECK_EQ(avisos, 1);
  // Garrafa nueva: sube y se cierra.
  g.air.empty = false;
  g.run(12 * H + 15 * M);
  CHECK(!g.guard().weak());
}

namespace {
// 30 min a 380 ppm con pulsos de 20 s cada 140 s; `cambio` toca la entrada de cada segundo.
bool avisa_garrafa(const std::function<void(Co2GuardInput &, int)> &cambio) {
  Co2Guard guard;
  Co2GuardInput in;
  in.have_ppm = in.demand = in.lights_on = true;
  in.target_ppm = 1200.0f;
  in.mix_wait_ms = 120000;
  for (int s = 0; s < 30 * 60; s++) {
    in.now_ms = 1000U + static_cast<uint32_t>(s) * 1000U;
    in.ppm = 380.0f;
    in.valve_open = s % 140 < 20;
    cambio(in, s);
    guard.step(in);
  }
  return guard.weak();
}
}  // namespace

TEST_CASE("guardián CO2: garrafa vacía sólo con luz, la puerta cerrada, menos de 400 ppm y pulsos en 20 min") {
  CHECK(avisa_garrafa([](Co2GuardInput &, int) {}));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int) { in.ppm = 400.0f; }));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int) { in.lights_on = false; }));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int s) { in.door_open_ms = static_cast<uint32_t>(s) * 1000U + 1U; }));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int) { in.door_unknown = true; }));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int) { in.exhaust_on = true; }));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int) { in.have_ppm = false; }));
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int) { in.valve_open = false; }));
  // El último pulso hace 25 min no dice nada; hace 15, sí.
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int s) { in.valve_open = in.valve_open && s < 5 * 60; }));
  CHECK(avisa_garrafa([](Co2GuardInput &in, int s) { in.valve_open = in.valve_open && s < 15 * 60; }));
  // Los pulsos con la puerta abierta se fueron por la puerta: recién cerrada, todavía no se sabe.
  CHECK(!avisa_garrafa([](Co2GuardInput &in, int s) {
    in.door_open_ms = s < 29 * 60 ? static_cast<uint32_t>(s) * 1000U + 1U : 0;
  }));
  // Una lectura que baila alrededor de 400 no abre y cierra el aviso.
  CHECK(avisa_garrafa([](Co2GuardInput &in, int s) { in.ppm = s < 20 * 60 ? 398.0f : 405.0f; }));
}

TEST_CASE("guardián CO2: bajo 400 ppm pero subiendo con los pulsos no es garrafa vacía") {
  const auto subiendo = [](int s, float ppm_min) { return 330.0f + ppm_min * static_cast<float>(s) / 60.0f; };
  // Garrafa nueva, y una sala grande con un regulador chico: 110 ppm por hora.
  CHECK(!avisa_garrafa([&](Co2GuardInput &in, int s) { in.ppm = std::min(395.0f, subiendo(s, 2.0f)); }));
  CHECK(!avisa_garrafa([&](Co2GuardInput &in, int s) { in.ppm = subiendo(s, 110.0f / 60.0f); }));
  // Avisó y cambiaron la garrafa a los 15 min: subiendo, sigue hasta pasar los 420.
  CHECK(avisa_garrafa([&](Co2GuardInput &in, int s) { in.ppm = s < 15 * 60 ? 330.0f : subiendo(s - 15 * 60, 4.0f); }));
  // Dejó de subir a los 12 min, todavía bajo 400.
  CHECK(avisa_garrafa([&](Co2GuardInput &in, int s) { in.ppm = subiendo(std::min(s, 12 * 60), 4.0f); }));
}

TEST_CASE("guardián CO2: garrafa vacía con el sensor ruidoso durante horas es un solo aviso") {
  GuardSim g;
  g.air.empty = true;
  g.air.ppm = 385.0;
  g.air.leak = 0.0;
  // ±10 ppm lentos: el promedio de 5 min también los sigue.
  g.air.override_reading = [](int64_t s, bool, double &r) {
    r = std::round(385.0 + 10.0 * std::sin(static_cast<double>(s) * 2.0 * 3.14159265 / 1200.0));
    return true;
  };
  int entradas = 0;
  bool antes = false;
  for (int64_t t = 10 * H + M; t <= 15 * H; t += M) {
    g.run(t);
    entradas += g.guard().empty() && !antes ? 1 : 0;
    antes = g.guard().empty();
  }
  CHECK(antes);
  CHECK_EQ(entradas, 1);
  int avisos = 0;
  for (const auto &t : g.sim.notifier.texts)
    avisos += t.find("garrafa") != std::string::npos && t.find("Sigue") == std::string::npos ? 1 : 0;
  CHECK_EQ(avisos, 1);
}

TEST_CASE("guardián CO2: garrafa nueva desde 330 ppm no avisa al subir; vacía horas después, avisa") {
  GuardSim g;
  g.air.ppm = 330.0;
  g.air.leak = 0.0;
  g.air.person = -0.03;
  g.air.noise = 3.0;
  for (int64_t t = 10 * H + M; t <= 12 * H; t += M) {
    g.run(t);
    CHECK(!g.guard().empty());
  }
  CHECK(g.air.ppm > 700.0);
  g.air.empty = true;
  g.air.person = -0.2;
  while (g.air.ppm > 415.0) g.run(g.sim.s + M);
  CHECK(!g.guard().empty());
  g.run(g.sim.s + 3 * M);
  CHECK(g.guard().empty());
}

TEST_CASE("guardián CO2: lejos del objetivo pero subiendo con los pulsos no avisa") {
  Co2Guard guard;
  Co2GuardInput in;
  in.have_ppm = in.demand = in.lights_on = true;
  in.target_ppm = 1200.0f;
  for (int s = 0; s < 3 * 3600; s++) {  // 110 ppm por hora: una sala grande con un regulador chico
    in.now_ms = 1000U + static_cast<uint32_t>(s) * 1000U;
    in.ppm = 500.0f + 110.0f * static_cast<float>(s) / 3600.0f;
    in.valve_open = s % 180 < 20;
    guard.step(in);
    CHECK(!guard.weak());
  }
}

TEST_CASE("guardián CO2: tras una caída por la puerta, la subida con los pulsos no avisa que no sube") {
  // 19-11: a las 13:22 el CO2 estaba en 1095; con la puerta abierta cayó a 477 y al cerrarla los pulsos lo subieron
  // a 714 en 7 min. Medido contra 1095 no «subía»: a la hora avisó que la garrafa podía estar vacía.
  GuardSim g;
  g.run(11 * H);
  CHECK(!g.guard().weak());
  g.air.leak = 0.003;  // puerta abierta: la sala se vacía hacia afuera aunque siga pulsando
  g.run(11 * H + 45 * M);
  CHECK(g.air.ppm < 700.0);
  g.air.leak = 0.00005;  // se cerró: los pulsos vuelven a subirlo
  g.run(12 * H + 15 * M);
  CHECK(!g.guard().weak());
  CHECK(!g.notified("no sube con los pulsos"));
}

namespace {
enum class WeakPause { DOOR_OPEN, DOOR_UNKNOWN, CO2_UNKNOWN };

void comprobar_ventana_no_sube(WeakPause pause) {
  Co2Guard guard;
  Co2GuardConfig config;
  config.weak_window_ms = 60000;
  guard.set_config(config);
  Co2GuardInput in;
  in.demand = true;
  in.have_ppm = true;
  in.ppm = 800.0f;  // no sube aunque se pidan pulsos; sin on_reading no interviene el congelado
  in.lights_on = true;

  // Media ventana válida, interrumpida antes de que pueda avisar.
  for (uint32_t ms = 0; ms <= 30000; ms += 10000) {
    in.now_ms = ms;
    in.valve_open = (ms / 10000) % 2 != 0;
    guard.step(in);
    CHECK(!guard.weak());
  }
  in.door_open_ms = pause == WeakPause::DOOR_OPEN ? 1000 : 0;
  in.door_unknown = pause == WeakPause::DOOR_UNKNOWN;
  in.have_ppm = pause != WeakPause::CO2_UNKNOWN;
  // Más de una ventana y suficientes pulsos: sin la guardia aparecería el aviso.
  for (uint32_t ms = 40000; ms <= 120000; ms += 10000) {
    in.now_ms = ms;
    in.valve_open = (ms / 10000) % 2 != 0;
    guard.step(in);
    CHECK(!guard.weak());
  }
  in.door_open_ms = 0;
  in.door_unknown = false;
  in.have_ppm = true;
  // Al volver, exige una ventana completa nueva; el tiempo previo no cuenta.
  for (uint32_t ms = 130000; ms <= 180000; ms += 10000) {
    in.now_ms = ms;
    in.valve_open = (ms / 10000) % 2 != 0;
    guard.step(in);
    CHECK(!guard.weak());
  }
  in.now_ms = 189999;
  guard.step(in);
  CHECK(!guard.weak());
  in.now_ms = 190000;
  guard.step(in);
  CHECK(guard.weak());  // control positivo: con puerta y lectura válidas sí detecta que no sube
}
}  // namespace

TEST_CASE("guardián CO2: la ventana no sube se reinicia con la puerta abierta") {
  comprobar_ventana_no_sube(WeakPause::DOOR_OPEN);
}

TEST_CASE("guardián CO2: la ventana no sube se reinicia con la puerta sin lectura") {
  comprobar_ventana_no_sube(WeakPause::DOOR_UNKNOWN);
}

TEST_CASE("guardián CO2: la ventana no sube se reinicia sin lectura de CO2") {
  comprobar_ventana_no_sube(WeakPause::CO2_UNKNOWN);
}

TEST_CASE("guardián CO2: con pulsos chicos, una sala que pierde y ruido, no bloquea nada") {
  GuardSim g(5000);  // pulso de fábrica: ~4 ppm por pulso, menos que el ruido
  g.air.leak = 0.0002;
  g.air.noise = 3.0;
  g.run(12 * H);
  CHECK(!g.guard().blocked());
}

TEST_CASE("guardián CO2: arriba del tope bloquea, y se suelta solo al bajar 100 ppm") {
  GuardSim g;
  g.air.ppm = 2100.0;
  g.air.noise = 3.0;
  g.run(10 * H + 1 * M);
  CHECK(g.guard().has(Co2Block::HIGH));
  CHECK(g.notified("pasó los 2000 ppm"));
  g.sim.room.manual(kValve, true, g.sim.ms(), 60000);
  g.run(g.sim.s + 10);
  CHECK_EQ(g.valve_ons_between(10 * H, g.sim.s), 0);
  g.air.ppm = 1950.0;  // entre el tope y la histéresis: sigue bloqueado
  g.run(g.sim.s + 30);
  CHECK(g.guard().has(Co2Block::HIGH));
  g.air.ppm = 1880.0;
  g.run(g.sim.s + 30);
  CHECK(!g.guard().has(Co2Block::HIGH));
  CHECK(g.notified("bajó de 1900 ppm"));
}

TEST_CASE("guardián CO2: un sensor mojado que salta sin sentido bloquea, y se suelta tras 10 min normales") {
  GuardSim g;
  g.air.ppm = 1250.0;
  g.run(10 * H + 10 * M);
  int64_t wet_until = 10 * H + 12 * M;
  g.air.override_reading = [&wet_until](int64_t s, bool, double &r) {
    if (s > wet_until) return false;
    const double crazy[] = {9000.0, 400.0, 30000.0, 2500.0, 450.0};
    r = crazy[(s / 5) % 5];
    return true;
  };
  g.run(10 * H + 12 * M);
  CHECK(g.guard().has(Co2Block::ERRATIC));
  CHECK(g.notified("saltan sin sentido"));
  g.run(10 * H + 20 * M);
  CHECK(g.guard().has(Co2Block::ERRATIC));  // todavía no pasaron 10 min limpios
  g.run(10 * H + 24 * M);
  CHECK(!g.guard().has(Co2Block::ERRATIC));
  CHECK(!g.guard().blocked());  // las lecturas locas no dejaron otro bloqueo colgado (ni alto ni subida)
}

TEST_CASE("guardián CO2: el pico real de un pulso cerca del sensor no cuenta como errático") {
  GuardSim g;
  g.air.noise = 3.0;
  // Sensor a centímetros de la salida: mientras la válvula está abierta y un rato después ve 600 ppm de más.
  int64_t last_open = -1000;
  g.air.override_reading = [&last_open](int64_t s, bool open, double &r) {
    if (open) last_open = s;
    if (s - last_open > 20) return false;
    r += 600.0;
    return true;
  };
  g.run(12 * H);
  CHECK(!g.guard().has(Co2Block::ERRATIC));
}

// ---- Master: ajustes y estado ----

namespace {
JsonDocument parse(const std::string &body) {
  JsonDocument d;
  CHECK(!deserializeJson(d, body));
  return d;
}
}  // namespace

TEST_CASE("guardián CO2: umbral de subida y tope se ajustan en Ajustes, con rango") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_rise_ppm_min":3})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_rise_ppm_min":"40"})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_max_ppm":6000})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_rise_ppm_min":45,"co2_max_ppm":2000})", at(10, 0), 0).status,
           200);
  auto settings = parse(m.api("GET", "/cp/api/settings", "", "", at(10, 0), 0).body);
  CHECK_EQ(settings["co2_rise_ppm_min"].as<int>(), 45);
  CHECK_EQ(settings["co2_max_ppm"].as<int>(), 2000);
  CHECK(std::fabs(m.room().co2_guard().config().rise_ppm_min - 45.0f) < 0.001f);
  CHECK(std::fabs(m.room().co2_guard().config().max_ppm - 2000.0f) < 0.001f);
  auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK(state["co2_guard"]["blocks"].is<JsonArray>());
  CHECK_EQ(state["co2_guard"]["blocks"].size(), 0u);
  CHECK_EQ(state["co2_guard"]["max_ppm"].as<int>(), 2000);
  CHECK_EQ(state["co2_guard"]["weak"].as<bool>(), false);
}

namespace {
constexpr uint32_t kPuertaT0 = 1000000U;  // ms de arranque: lejos de cero
constexpr uint32_t kPuertaMinuto = 60000U;

// Una sala con válvula de gas y una puerta. El CO2 llega una sola vez: después sólo corren ticks, así que un bloqueo
// de puerta sale del tiempo y no de un evento nuevo.
void cuarto_con_puerta(Master &m) {
  RoomConfig cfg;
  cfg.roles["co2_valvula"] = {"gas/valve"};
  cfg.roles["puerta"] = {"clima1/puerta"};
  m.room().configure(cfg);
  m.room().on_sensor("gas/co2", 800.0f, kPuertaT0, at(10, 0));
}

// Corre la sala cada 10 s, sólo con ticks, desde `desde` hasta `hasta` (ms).
void correr_sin_eventos(Master &m, uint32_t desde, uint32_t hasta) {
  for (uint32_t ms = desde; ms <= hasta; ms += 10000U) m.room().tick(at(10, 0), ms);
}
}  // namespace

TEST_CASE("guardián CO2: puerta abierta 4 min no bloquea y 5 min bloquea sin eventos nuevos") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":61})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":5})", at(10, 0), 0).status, 200);
  cuarto_con_puerta(m);
  m.room().on_sensor("clima1/puerta", 1.0f, kPuertaT0, at(10, 0));
  correr_sin_eventos(m, kPuertaT0, kPuertaT0 + 4 * kPuertaMinuto);
  CHECK(!m.room().co2_guard().blocked());
  correr_sin_eventos(m, kPuertaT0 + 4 * kPuertaMinuto + 10000U, kPuertaT0 + 5 * kPuertaMinuto);
  CHECK(m.room().co2_guard().blocked());
  // Corte buscado, no falla: se ve en la portada pero no avisa.
  const uint32_t ahora = kPuertaT0 + 5 * kPuertaMinuto;
  CHECK(m.api("GET", "/cp/api/state", "", "", at(10, 0), ahora).body.find(R"("kind":"puerta")") != std::string::npos);
  CHECK(m.api("GET", "/cp/api/alerts", "", "", at(10, 0), ahora).body.find("co2-puerta") == std::string::npos);
}

TEST_CASE("guardián CO2: al cerrar la puerta se suelta el bloqueo de puerta") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":5})", at(10, 0), 0).status, 200);
  cuarto_con_puerta(m);
  m.room().on_sensor("clima1/puerta", 1.0f, kPuertaT0, at(10, 0));
  correr_sin_eventos(m, kPuertaT0, kPuertaT0 + 5 * kPuertaMinuto);
  CHECK(m.room().co2_guard().blocked());
  const uint32_t cierre = kPuertaT0 + 5 * kPuertaMinuto + 10000U;
  m.room().on_sensor("clima1/puerta", 0.0f, cierre, at(10, 0));
  m.room().tick(at(10, 0), cierre);
  CHECK(!m.room().co2_guard().blocked());
}

TEST_CASE("guardián CO2: con co2_door_min en 0 la puerta nunca bloquea") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":0})", at(10, 0), 0).status, 200);
  cuarto_con_puerta(m);
  m.room().on_sensor("clima1/puerta", 1.0f, kPuertaT0, at(10, 0));
  correr_sin_eventos(m, kPuertaT0, kPuertaT0 + 60 * kPuertaMinuto);
  CHECK(!m.room().co2_guard().blocked());
}

TEST_CASE("guardián CO2: sin puerta elegida (sin rol puerta) nada corta el gas aunque haya minutos puestos") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":5})", at(10, 0), 0).status, 200);
  RoomConfig cfg;
  cfg.roles["co2_valvula"] = {"gas/valve"};
  m.room().configure(cfg);
  m.room().on_sensor("gas/co2", 800.0f, kPuertaT0, at(10, 0));
  m.room().on_sensor("clima1/puerta", 1.0f, kPuertaT0, at(10, 0));  // un binario prendido, pero no es la puerta
  correr_sin_eventos(m, kPuertaT0, kPuertaT0 + 60 * kPuertaMinuto);
  CHECK(!m.room().co2_guard().blocked());
}
