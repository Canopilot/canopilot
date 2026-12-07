// Caracterización del paso 3 para riego: hora ausente, lectura vencida a mitad de corrida,
// reconexión, reinicio con la corrida en RAM perdida, y el orden de válvula y bomba
// (apertura, parada, el tick en que se sueltan juntas, y el plazo después del corte por válvula vencida).
#include "harness.h"
#include "room_sim.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

const char *const kZona = "riego1/zona1";
const char *const kZona2 = "riego1/zona2";
const char *const kBomba = "riego1/bomba";
// El plazo del equipo se cuenta desde que el master manda la orden, más el margen kPumpTimerGraceMs.
constexpr int64_t kGracia = kPumpTimerGraceMs / 1000;

ZoneProgram zona_con_turnos(int count, float seconds, int start_min, int every_min) {
  ZoneProgram z;
  z.enabled = true;
  z.blocks = {ProgramBlock{count, seconds, start_min, every_min}};
  return z;
}

void luz_horaria(Room &room, int32_t on_minute, int32_t minutes_on) {
  PhaseTable table;
  Phase phase = table.active();
  phase.lights_on_minute = on_minute;
  phase.light_minutes = minutes_on;
  table.upsert(phase);
  room.set_phases(table, cptest::at_second(0), 0);
}

void ver(Sim &sim, const char *output, bool on) {
  sim.room.on_device_state(output, on, sim.wall(), sim.ms());
}

void tick(Sim &sim) { sim.room.tick(sim.wall(), sim.ms()); }

std::vector<std::string> secuencia(const std::vector<Command> &sent) {
  std::vector<std::string> out;
  for (const auto &c : sent)
    if (c.kind == CommandKind::SWITCH) out.push_back(c.output + (c.on ? "+" : "-"));
  return out;
}

std::vector<std::string> desde(const std::vector<Command> &sent, size_t begin) {
  std::vector<Command> tail(sent.begin() + static_cast<std::ptrdiff_t>(begin), sent.end());
  return secuencia(tail);
}

std::vector<Command> desde_cmds(const std::vector<Command> &sent, size_t begin) {
  return std::vector<Command>(sent.begin() + static_cast<std::ptrdiff_t>(begin), sent.end());
}

std::string unir(const std::vector<std::string> &partes) {
  std::string s;
  for (size_t i = 0; i < partes.size(); ++i) {
    if (i != 0) s += ' ';
    s += partes[i];
  }
  return s;
}

bool tiene_aviso_cierre(const Room &room) {
  const auto &active = room.alerts().active();
  for (const auto &alert : active)
    if (alert.first.rfind("riego-cierre-sin-confirmar", 0) == 0) return true;
  return false;
}

// Lleva un riego manual hasta bombeo, con válvula y bomba observadas abiertas.
void hasta_bombeo(Sim &sim, uint32_t duration_ms) {
  sim.s = 10 * H;
  CHECK(sim.room.irrigate_manual(1, duration_ms));
  tick(sim);
  ver(sim, kZona, true);
  sim.s += 1;
  tick(sim);
  ver(sim, kBomba, true);
  ver(sim, kZona, true);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pumping"));
}

// Parada pedida y un tick: la bomba ya salió OFF y la corrida espera su confirmación.
void pedir_parada(Sim &sim) {
  sim.room.stop_irrigation();
  sim.s += 1;
  tick(sim);
}

void avanzar_sin_confirmar_bomba(Sim &sim, int64_t hasta, bool renovar_valvula) {
  while (sim.s < hasta) {
    sim.s += 1;
    ver(sim, kBomba, true);
    if (renovar_valvula) ver(sim, kZona, true);
    tick(sim);
  }
}

// Segundos desde `abierta` hasta el OFF de la bomba por válvula vencida. -1 si no corta en 200 s.
// En el tick del corte renueva la bomba, que es lo que el lazo hace antes de mirar la orden.
int64_t segundos_hasta_corte(Sim &sim, int64_t abierta) {
  for (int i = 0; i < 200; ++i) {
    sim.s += 1;
    tick(sim);
    ver(sim, kBomba, true);
    const auto bomba = sim.io.to(kBomba);
    if (!bomba.empty() && !bomba.back().on &&
        bomba.back().cause.find("bomba sin válvula abierta") == 0)
      return sim.s - abierta;
  }
  return -1;
}

// Equipos que obedecen su última orden, salvo la bomba sorda: una vez prendida, ignora el OFF y sigue informando ON.
void equipos(Sim &sim, bool bomba_sorda) {
  for (const char *out : {kZona, kBomba}) {
    const auto ordenes = sim.io.to(out);
    if (ordenes.empty()) continue;
    ver(sim, out, ordenes.back().on || (bomba_sorda && std::string(out) == kBomba));
  }
}

// Dos zonas en cola; la bomba nunca confirma su OFF y la válvula 1 sigue informando abierta.
// Devuelve el segundo en que el riego se corta por la espera vencida; -1 si no corta.
int64_t hasta_corte_de_cola(Sim &sim) {
  sim.s = 10 * H;
  CHECK(sim.room.irrigate_manual(1, 20 * 1000));
  CHECK(sim.room.irrigate_manual(2, 20 * 1000));
  tick(sim);
  ver(sim, kZona, true);
  sim.s += 1;
  tick(sim);
  ver(sim, kBomba, true);
  ver(sim, kZona, true);
  for (int i = 0; i < 300; ++i) {
    sim.s += 1;
    ver(sim, kZona, true);
    tick(sim);
    if (!sim.room.irrigation().running()) return sim.s;
  }
  return -1;
}

}  // namespace

TEST_CASE("riego: sin hora el programa no pide y el manual corre con journal --:--") {
  Sim prog;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 0, 120)};
  prog.room.configure(cfg);
  // no_time() trae sec_of_day 0. El turno cae a las 00:00 (luz al minuto 0, start_min 0), dentro de
  // la gracia de 120 s. program_today() sale vacío con hora inválida aunque haya un pedido anotado:
  // si se pide, aparecen órdenes y una corrida.
  luz_horaria(prog.room, 0, 600);
  prog.time_valid = false;
  prog.start_at(0);
  prog.run_until(2 * M);
  CHECK(prog.io.to(kZona).empty());
  CHECK(prog.io.to(kBomba).empty());
  CHECK(prog.room.irrigation().runs().empty());

  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.time_valid = false;
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(10 * H + 10 * M);
  CHECK_EQ(unir(secuencia(sim.io.sent)),
           std::string(kZona) + "+ " + kBomba + "+ " + kBomba + "- " + kZona + "-");
  CHECK(sim.when(kZona, true) < sim.when(kBomba, true));
  CHECK(sim.when(kBomba, false) < sim.when(kZona, false));
  CHECK_EQ(sim.room.irrigation().runs().size(), 1U);
  if (!sim.room.irrigation().runs().empty()) CHECK_EQ(sim.room.irrigation().runs()[0].at, std::string("--:--"));
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("riego: una lectura de válvula que vence bombeando corta la bomba y deja la válvula abierta") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  const int64_t abierta = sim.s;
  // La válvula no vuelve a informar. La bomba sí, para que el corte no se confunda con las dos calladas.
  // 180 s de edad (kDefaultSignalMaxAgeMs) y el borrado es estricto: el corte cae en el segundo 181.
  // Un vencimiento a los 190 s (corte en el 191) no pasa. El lazo sigue hasta 200 por si no corta.
  const int64_t demora = segundos_hasta_corte(sim, abierta);
  CHECK_EQ(demora, static_cast<int64_t>(181));
  CHECK_EQ(sim.io.to(kZona).size(), 1U);
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!sim.io.to(kBomba).back().on);
  bool valvula = false;
  CHECK(!sim.room.observed(kZona, valvula));
}

TEST_CASE("riego: al reconectar la válvula y la bomba no se vuelve a mandar la bomba sin válvula fresca") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 5 * 60 * 1000);
  sim.room.on_device_unknown(kZona, sim.wall(), sim.ms(), "mqtt: sin conexión");
  sim.room.forget_sent(kZona);
  sim.room.on_device_unknown(kBomba, sim.wall(), sim.ms(), "mqtt: sin conexión");
  sim.room.forget_sent(kBomba);
  const size_t corte = sim.io.sent.size();
  sim.s += 1;
  tick(sim);
  CHECK_EQ(unir(desde(sim.io.sent, corte)), std::string(kZona) + "+ " + kBomba + "-");
  CHECK(sim.cause_of(kBomba, false).find("bomba sin válvula abierta") == 0);

  ver(sim, kZona, true);
  ver(sim, kBomba, true);
  const size_t vuelta = sim.io.sent.size();
  sim.s += 1;
  tick(sim);
  const std::string vuelta_orden = unir(desde(sim.io.sent, vuelta));
  CHECK(vuelta_orden.empty() || vuelta_orden == std::string(kBomba) + "-");
  const auto bomba = sim.io.to(kBomba);
  CHECK(!bomba.empty() && !bomba.back().on);
  const auto zona = sim.io.to(kZona);
  CHECK(!zona.empty() && zona.back().on);
}

TEST_CASE("riego: la apertura manda la válvula antes que la bomba y la parada al revés") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(10 * H + 10 * M);
  CHECK_EQ(unir(secuencia(sim.io.sent)),
           std::string(kZona) + "+ " + kBomba + "+ " + kBomba + "- " + kZona + "-");
}

TEST_CASE("riego: al reiniciar, el cierre espera que la bomba confirme el apagado") {
  Sim viva;
  viva.room.configure(cptest::irrigation_room());
  hasta_bombeo(viva, 5 * 60 * 1000);

  Sim nueva;
  nueva.room.configure(cptest::irrigation_room());
  nueva.s = viva.s;
  ver(nueva, kZona, true);
  ver(nueva, kBomba, true);
  tick(nueva);
  CHECK_EQ(unir(secuencia(nueva.io.sent)), std::string(kBomba) + "-");
  CHECK(!nueva.room.irrigation().running());
  nueva.s += 2;
  tick(nueva);
  CHECK(nueva.io.to(kZona).empty());
  ver(nueva, kBomba, false);
  nueva.s += 1;
  tick(nueva);
  CHECK_EQ(unir(secuencia(nueva.io.sent)), std::string(kBomba) + "- " + kZona + "-");
  CHECK(!tiene_aviso_cierre(nueva.room));
}

TEST_CASE("riego: una parada sin confirmación espera el toggle_after de la bomba") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  hasta_bombeo(sim, 5 * 60 * 1000);
  const auto inicio_bomba = sim.io.to(kBomba).front();
  CHECK(inicio_bomba.on && inicio_bomba.hw_max_s > 8U);
  const int64_t tope = sim.s + inicio_bomba.hw_max_s + kGracia;
  pedir_parada(sim);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pump_stopped"));
  CHECK(!sim.io.to(kBomba).back().on);
  avanzar_sin_confirmar_bomba(sim, tope - 1, true);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pump_stopped"));
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!tiene_aviso_cierre(sim.room));
  avanzar_sin_confirmar_bomba(sim, tope, true);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(!sim.room.irrigation().running());
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: el atajo de pausa también mantiene la válvula hasta cerrar la bomba") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 5 * 60 * 1000);
  const int64_t tope = sim.s + sim.io.to(kBomba).front().hw_max_s + kGracia;
  sim.room.set_shortcut("pausa", "Pausar riego", {{"riego", "off"}}, sim.ms());
  const size_t antes = sim.io.sent.size();
  sim.s += 1;
  tick(sim);
  // La bomba sale primero; la válvula en curso no se cierra (las otras, que nunca abrieron, pueden recibir su OFF).
  const auto ordenes = desde(sim.io.sent, antes);
  CHECK(!ordenes.empty() && ordenes.front() == std::string(kBomba) + "-");
  CHECK(std::find(ordenes.begin(), ordenes.end(), std::string(kZona) + "-") == ordenes.end());
  CHECK(sim.io.to(kZona).back().on);
  avanzar_sin_confirmar_bomba(sim, tope, true);
  CHECK_EQ(sim.when(kZona, false), tope);
}

TEST_CASE("riego: al reiniciar sin temporizador conocido, la válvula cierra al vencer la espera con aviso") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  sim.s = 10 * H;
  ver(sim, kZona, true);
  tick(sim);
  CHECK_EQ(unir(secuencia(sim.io.sent)), std::string(kBomba) + "-");
  const int64_t tope = sim.s + 5;
  avanzar_sin_confirmar_bomba(sim, tope - 1, true);
  CHECK(sim.io.to(kZona).empty());
  avanzar_sin_confirmar_bomba(sim, tope, true);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: tras cortar la bomba por válvula vencida, el cierre espera el toggle_after") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  const int64_t abierta = sim.s;
  const int64_t tope = abierta + sim.io.to(kBomba).front().hw_max_s + kGracia;
  CHECK_EQ(segundos_hasta_corte(sim, abierta), 181);
  avanzar_sin_confirmar_bomba(sim, tope - 1, false);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pump_stopped"));
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!tiene_aviso_cierre(sim.room));
  avanzar_sin_confirmar_bomba(sim, tope, false);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: un riego manual con plazo fuera de secuencia no se toma por una recuperación") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  sim.room.manual(kZona, true, sim.ms(), 10 * 60 * 1000);
  sim.run_until(10 * H + 3);
  const size_t antes = sim.io.sent.size();
  sim.room.manual(kBomba, true, sim.ms(), 10 * 60 * 1000);
  sim.run_until(10 * H + 120);
  int prende = 0, apaga = 0;
  for (const auto &c : desde_cmds(sim.io.sent, antes))
    if (c.output == kBomba && c.kind == CommandKind::SWITCH) (c.on ? prende : apaga)++;
  CHECK_EQ(prende, 1);
  CHECK_EQ(apaga, 0);
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: al reiniciar con sólo la válvula observada ON, apaga la bomba y cierra al verla OFF sin esperar el plazo") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.s = 10 * H;
  ver(sim, kZona, true);
  tick(sim);
  CHECK_EQ(unir(secuencia(sim.io.sent)), std::string(kBomba) + "-");
  sim.s += 2;
  tick(sim);
  CHECK(sim.io.to(kZona).empty());
  ver(sim, kBomba, false);
  sim.s += 1;
  tick(sim);
  CHECK_EQ(unir(secuencia(sim.io.sent)), std::string(kBomba) + "- " + kZona + "-");
  CHECK(!tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: el plazo de la bomba de una corrida anterior no alarga la espera de la siguiente") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 10 * 60 * 1000));
  sim.run_until(10 * H + 60);
  CHECK(sim.io.to(kBomba).front().hw_max_s > 500U);
  sim.room.stop_irrigation();
  sim.run_until(10 * H + 70);
  CHECK(!sim.room.irrigation().running());
  // Zona 2, parada con la bomba nunca prendida y sin que conteste: vale el plazo de respaldo (120 s), no el viejo.
  CHECK(sim.room.irrigate_manual(2, 10 * 60 * 1000));
  tick(sim);
  sim.room.stop_irrigation();
  sim.s += 1;
  tick(sim);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pump_stopped"));
  const int64_t parada = sim.s;
  while (sim.room.irrigation().running() && sim.s < parada + 700) {
    sim.s += 1;
    tick(sim);
  }
  CHECK_EQ(sim.s - parada, static_cast<int64_t>(120));
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: si el equipo no aplica plazo propio, la parada espera el plazo de respaldo y no un toggle_after inexistente") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 20000;
  sim.room.configure(cfg);
  sim.io.hw_timer = false;
  hasta_bombeo(sim, 10 * 60 * 1000);
  CHECK(sim.io.to(kBomba).front().hw_max_s > 500U);
  pedir_parada(sim);
  const int64_t parada = sim.s;
  avanzar_sin_confirmar_bomba(sim, parada + 19, true);
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!tiene_aviso_cierre(sim.room));
  avanzar_sin_confirmar_bomba(sim, parada + 20, true);
  CHECK_EQ(sim.when(kZona, false), parada + 20);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: si la válvula informa OFF durante la espera de la bomba, se reenvía ON con un plazo que cubre lo que falta") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  const int64_t tope = sim.s + sim.io.to(kBomba).front().hw_max_s + kGracia;
  pedir_parada(sim);
  const int64_t espera = sim.s;
  bool valvula_on = true;
  size_t vistas = sim.io.to(kZona).size();
  int64_t reenvio = -1;
  uint32_t plazo = 0;
  while (sim.s < tope) {
    sim.s += 1;
    if (sim.s == espera + 3) valvula_on = false;  // la válvula se cierra sola, con la bomba todavía prendida
    ver(sim, kBomba, true);
    ver(sim, kZona, valvula_on);
    tick(sim);
    const auto zona = sim.io.to(kZona);
    for (; vistas < zona.size(); ++vistas) {
      if (!zona[vistas].on || reenvio >= 0) continue;
      reenvio = sim.s;
      plazo = zona[vistas].hw_max_s;
      valvula_on = true;  // el equipo obedece
    }
  }
  CHECK(reenvio > espera + 3);
  CHECK(reenvio <= espera + 12);
  CHECK(static_cast<int64_t>(plazo) >= tope - reenvio);
  CHECK(static_cast<int64_t>(plazo) <= tope - reenvio + 31);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: el plazo de una bomba ya vista apagada no cierra por vencida la recuperación siguiente") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.s = 10 * H;
  ver(sim, kZona, true);
  ver(sim, kBomba, true);
  sim.room.on_irrigation_pump_timer(kBomba, 60000, sim.ms());
  tick(sim);
  sim.s += 1;
  ver(sim, kBomba, false);
  ver(sim, kZona, true);
  tick(sim);
  CHECK_EQ(sim.when(kZona, false), 10 * H + 1);
  // Pasan 10 min sin que la bomba informe; otra válvula nunca mandada aparece abierta sin dueño.
  for (int i = 0; i < 600; ++i) {
    sim.s += 1;
    ver(sim, kZona, false);
    tick(sim);
  }
  const int64_t aparece = sim.s + 1;
  for (int i = 0; i < 130; ++i) {
    sim.s += 1;
    ver(sim, kZona, false);
    ver(sim, kZona2, true);
    tick(sim);
  }
  // Sin plazo vigente vale el de respaldo (120 s), no el de la corrida vieja, que ya estaba vencido.
  CHECK_EQ(sim.when(kZona2, false) - aparece, static_cast<int64_t>(120));
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: un riego pedido durante la espera de la recuperación no la borra ni corre sin la bomba") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.s = 10 * H;
  ver(sim, kZona, true);
  ver(sim, kBomba, true);
  tick(sim);
  CHECK_EQ(unir(secuencia(sim.io.sent)), std::string(kBomba) + "-");
  sim.s += 5;
  ver(sim, kZona, true);
  ver(sim, kBomba, true);
  CHECK(sim.room.irrigate_manual(2, 60 * 1000));
  tick(sim);
  // La válvula recuperada sigue abierta hasta ver la bomba apagada, y la zona 2 espera a que ella cierre.
  CHECK(sim.io.to(kZona).empty());
  CHECK(sim.io.to(kZona2).empty());
  ver(sim, kBomba, false);
  sim.s += 1;
  tick(sim);
  CHECK_EQ(sim.when(kZona, false), sim.s);
  sim.applied_commands = sim.io.sent.size();
  sim.run_until(sim.s + 120);
  CHECK(sim.when(kZona2, true) > sim.when(kZona, false));
  CHECK(sim.when(kBomba, true) > sim.when(kZona2, true));
  bool completada = false;
  for (const auto &run : sim.room.irrigation().runs())
    if (run.zone == 2) completada = run.completed && run.cut.empty();
  CHECK(completada);
}

TEST_CASE("riego: la cola no abre la zona siguiente hasta ver cerrada la anterior") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  const int64_t corte = hasta_corte_de_cola(sim);
  CHECK(corte > 0);
  CHECK_EQ(sim.when(kZona, false), corte);
  for (int i = 0; i < 3; ++i) {
    sim.s += 1;
    ver(sim, kZona, true);
    tick(sim);
  }
  CHECK(sim.io.to(kZona2).empty());
  // La válvula y la bomba confirman cerradas: la cola sigue, sin aviso de cola abortada.
  ver(sim, kZona, false);
  ver(sim, kBomba, false);
  sim.s += 1;
  tick(sim);
  sim.s += 1;
  tick(sim);
  CHECK(!sim.io.to(kZona2).empty() && sim.io.to(kZona2).back().on);
  CHECK(sim.room.alerts().active().count("riego-cola-abortada") == 0);
}

TEST_CASE("riego: vencida la espera sin ver cerrada la zona anterior, la cola se aborta con aviso") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  const int64_t corte = hasta_corte_de_cola(sim);
  CHECK(corte > 0);
  for (int i = 0; i < 60; ++i) {
    sim.s += 1;
    ver(sim, kZona, true);
    tick(sim);
  }
  CHECK(sim.io.to(kZona2).empty());
  CHECK_EQ(sim.room.irrigation().queued(), static_cast<size_t>(0));
  CHECK(!sim.room.irrigation().running());
  CHECK(sim.room.alerts().active().count("riego-cola-abortada") == 1);
}

TEST_CASE("riego: una válvula manual que vence antes que su bomba espera el apagado de la bomba") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.s = 10 * H;
  tick(sim);
  sim.room.manual(kZona, true, sim.ms(), 60 * 1000);
  int64_t bomba_on = -1;
  while (bomba_on < 0) {
    sim.s += 1;
    if (sim.s == 10 * H + 3) sim.room.manual(kBomba, true, sim.ms(), 5 * 60 * 1000);
    equipos(sim, true);
    tick(sim);
    if (!sim.io.to(kBomba).empty()) bomba_on = sim.s;
  }
  const int64_t tope = bomba_on + sim.io.to(kBomba).front().hw_max_s + kGracia;
  while (sim.s < tope - 1) {
    sim.s += 1;
    equipos(sim, true);
    tick(sim);
  }
  // La válvula venció a los 60 s, pero sigue abierta hasta que la bomba confirme o venza su plazo.
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!tiene_aviso_cierre(sim.room));
  sim.s += 1;
  equipos(sim, true);
  tick(sim);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(tiene_aviso_cierre(sim.room));
  const auto orden = secuencia(sim.io.sent);
  const auto cerrar = [&](const char *out) {
    return std::find(orden.begin(), orden.end(), std::string(out) + "-") - orden.begin();
  };
  CHECK(cerrar(kBomba) < cerrar(kZona));
}

TEST_CASE("riego: el atajo de riego off sobre un riego manual apaga la bomba primero y la válvula espera") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.s = 10 * H;
  tick(sim);
  sim.room.manual(kZona, true, sim.ms(), 10 * 60 * 1000);
  int64_t bomba_on = -1;
  for (int i = 0; i < 4; ++i) {
    sim.s += 1;
    if (sim.s == 10 * H + 3) sim.room.manual(kBomba, true, sim.ms(), 10 * 60 * 1000);
    equipos(sim, true);
    tick(sim);
    if (bomba_on < 0 && !sim.io.to(kBomba).empty()) bomba_on = sim.s;
  }
  const int64_t tope = bomba_on + sim.io.to(kBomba).front().hw_max_s + kGracia;
  const size_t antes = sim.io.sent.size();
  sim.room.set_shortcut("pausa", "Pausar riego", {{"riego", "off"}}, sim.ms());
  while (sim.s < tope - 1) {
    sim.s += 1;
    equipos(sim, true);
    tick(sim);
  }
  const auto ordenes = desde(sim.io.sent, antes);
  CHECK(!ordenes.empty() && ordenes.front() == std::string(kBomba) + "-");
  CHECK(std::find(ordenes.begin(), ordenes.end(), std::string(kZona) + "-") == ordenes.end());
  CHECK(!tiene_aviso_cierre(sim.room));
  sim.s += 1;
  equipos(sim, true);
  tick(sim);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: un OFF manual de la válvula durante la espera de la bomba se anota, sin aviso: el plazo vencido es el que avisa") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  pedir_parada(sim);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pump_stopped"));
  sim.room.manual(kZona, false, sim.ms(), 0);
  for (int i = 0; i < 5; ++i) {
    sim.s += 1;
    ver(sim, kBomba, true);
    ver(sim, kZona, true);
    tick(sim);
  }
  // Bomba primero: la válvula sigue abierta, y el pedido queda anotado una sola vez; el usuario lo pidió: nada que avisar.
  CHECK(sim.io.to(kZona).back().on);
  int notas = 0;
  for (const auto &rec : sim.log.records)
    if (rec.kind == LogKind::EVENT && rec.id == kZona && rec.value == "cierre diferido") notas++;
  CHECK_EQ(notas, 1);
  CHECK(sim.room.alerts().active().count(std::string("riego-cierre-diferido:") + kZona) == 0);
}

TEST_CASE("riego: el aviso de cierre sin confirmar de la recuperación sigue hasta ver la bomba OFF") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  sim.s = 10 * H;
  ver(sim, kZona, true);
  tick(sim);
  avanzar_sin_confirmar_bomba(sim, sim.s + 5, true);
  CHECK(tiene_aviso_cierre(sim.room));
  // La válvula cerrada no resuelve el aviso mientras la bomba siga sin verse OFF.
  ver(sim, kZona, false);
  sim.s += 1;
  ver(sim, kBomba, true);
  tick(sim);
  CHECK(tiene_aviso_cierre(sim.room));
  ver(sim, kBomba, false);
  sim.s += 1;
  tick(sim);
  CHECK(!tiene_aviso_cierre(sim.room));
}

namespace {

// Válvula manual de 60 s y bomba manual de 5 min: la válvula vence antes que su bomba. La bomba es sorda (ignora su OFF
// y sigue informando ON) y la válvula cierra sola al vencer su propio toggle_after, más corto que el de la bomba.
// Con obedece_el_on=false la válvula no atiende ningún ON posterior (queda cerrada).
struct CierreFueraDeSecuencia {
  int64_t tope{-1};  // fin del plazo de la bomba
  int64_t cerro{-1};  // segundo en que el equipo vio cerrarse la válvula por su propio toggle_after
  int64_t reenvio{-1};  // segundo del primer ON de la válvula después del inicial
  uint32_t plazo{0};  // su toggle_after
  int cerrada_con_bomba_on{0};  // segundos con la válvula cerrada entre el reenvío y el tope
};

CierreFueraDeSecuencia valvula_que_cierra_sola(Sim &sim, bool obedece_el_on) {
  CierreFueraDeSecuencia out;
  sim.s = 10 * H;
  tick(sim);
  sim.room.manual(kZona, true, sim.ms(), 60 * 1000);
  bool valvula_on = false;
  int64_t vence = INT64_MAX;
  size_t vistas = 0;
  bool bomba_vista = false;
  while (out.tope < 0 || sim.s < out.tope) {
    sim.s += 1;
    if (sim.s == 10 * H + 3) sim.room.manual(kBomba, true, sim.ms(), 5 * 60 * 1000);
    const auto zona = sim.io.to(kZona);
    for (; vistas < zona.size(); ++vistas) {
      if (vistas > 0 && zona[vistas].on && out.reenvio < 0) {
        out.reenvio = sim.s;
        out.plazo = zona[vistas].hw_max_s;
      }
      if (vistas > 0 && zona[vistas].on && !obedece_el_on) continue;
      valvula_on = zona[vistas].on;
      vence = zona[vistas].on ? sim.s + zona[vistas].hw_max_s : INT64_MAX;
    }
    if (sim.s >= vence) {
      if (out.cerro < 0) out.cerro = sim.s;
      valvula_on = false;
    }
    ver(sim, kZona, valvula_on);
    if (bomba_vista) ver(sim, kBomba, true);
    if (out.reenvio >= 0 && out.tope >= 0 && sim.s > out.reenvio && sim.s < out.tope && !valvula_on)
      out.cerrada_con_bomba_on++;
    tick(sim);
    if (!bomba_vista && !sim.io.to(kBomba).empty()) {
      bomba_vista = true;
      out.tope = sim.s + sim.io.to(kBomba).front().hw_max_s + kGracia;
    }
  }
  return out;
}

}  // namespace

TEST_CASE("riego: si la válvula de un cierre en espera se cierra sola con la bomba sin confirmar, se reabre con un plazo que cubre lo que falta") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  const auto r = valvula_que_cierra_sola(sim, true);
  CHECK(r.reenvio > 10 * H + 60);
  CHECK(static_cast<int64_t>(r.plazo) >= r.tope - r.reenvio);
  CHECK(static_cast<int64_t>(r.plazo) <= r.tope - r.reenvio + 31);
  CHECK_EQ(r.cerrada_con_bomba_on, 0);
  CHECK_EQ(sim.when(kZona, false), r.tope);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: una válvula cerrada sola con la bomba sin confirmar deja el aviso de cierre hasta ver la bomba OFF") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  const auto r = valvula_que_cierra_sola(sim, false);
  CHECK(r.reenvio > 0);
  // Vencida la espera la válvula se ve cerrada y la bomba no: el aviso se levanta igual y la válvula sola no lo borra.
  CHECK(tiene_aviso_cierre(sim.room));
  for (int i = 0; i < 3; ++i) {
    sim.s += 1;
    ver(sim, kZona, false);
    ver(sim, kBomba, true);
    tick(sim);
  }
  CHECK(tiene_aviso_cierre(sim.room));
  ver(sim, kBomba, false);
  sim.s += 1;
  tick(sim);
  CHECK(!tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: un OFF manual de la válvula del riego mientras bombea es un pedido de parada: bomba primero y la válvula espera") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  const int64_t tope = sim.s + sim.io.to(kBomba).front().hw_max_s + kGracia;
  const size_t antes = sim.io.sent.size();
  sim.room.manual(kZona, false, sim.ms(), 0);
  sim.s += 1;
  ver(sim, kBomba, true);
  ver(sim, kZona, true);
  tick(sim);
  const auto ordenes = desde(sim.io.sent, antes);
  CHECK(!ordenes.empty() && ordenes.front() == std::string(kBomba) + "-");
  CHECK(std::find(ordenes.begin(), ordenes.end(), std::string(kZona) + "-") == ordenes.end());
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pump_stopped"));
  avanzar_sin_confirmar_bomba(sim, tope - 1, true);
  CHECK(sim.io.to(kZona).back().on);
  CHECK(!tiene_aviso_cierre(sim.room));
  avanzar_sin_confirmar_bomba(sim, tope, true);
  CHECK_EQ(sim.when(kZona, false), tope);
  CHECK(tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: un OFF manual de la válvula del riego mientras bombea la cierra cuando la bomba confirma su OFF") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  sim.room.manual(kZona, false, sim.ms(), 0);
  sim.s += 1;
  tick(sim);
  CHECK(!sim.io.to(kBomba).back().on);
  CHECK(sim.io.to(kZona).back().on);
  ver(sim, kBomba, false);
  for (int i = 0; i < 3; ++i) {
    sim.s += 1;
    tick(sim);
  }
  CHECK(!sim.io.to(kZona).back().on);
  const auto orden = secuencia(sim.io.sent);
  const auto cerrar = [&](const char *out) {
    return std::find(orden.begin(), orden.end(), std::string(out) + "-") - orden.begin();
  };
  CHECK(cerrar(kBomba) < cerrar(kZona));
  CHECK(!tiene_aviso_cierre(sim.room));
}

TEST_CASE("riego: una válvula que no confirma su cierre vence el plazo y la cola se aborta con aviso") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  sim.s = 10 * H;
  CHECK(sim.room.irrigate_manual(1, 20 * 1000));
  CHECK(sim.room.irrigate_manual(2, 20 * 1000));
  int64_t cerrando = -1;
  for (int i = 0; i < 120 && (cerrando < 0 || sim.s < cerrando + 4); ++i) {
    tick(sim);
    equipos(sim, false);
    ver(sim, kZona, true);  // la válvula 1 nunca informa su cierre
    if (cerrando < 0 && std::string(sim.room.irrigation().stage()) == "valve_closed") cerrando = sim.s;
    if (cerrando >= 0) {
      CHECK_EQ(sim.room.irrigation().queued(), static_cast<size_t>(1));
      CHECK(sim.room.alerts().active().count("riego-cola-abortada") == 0);
    }
    sim.s += 1;
  }
  CHECK(cerrando > 0);
  for (int i = 0; i < 3; ++i) {
    sim.s += 1;
    ver(sim, kZona, true);
    tick(sim);
  }
  CHECK(sim.io.to(kZona2).empty());
  CHECK_EQ(sim.room.irrigation().queued(), static_cast<size_t>(0));
  CHECK(sim.room.alerts().active().count("riego-cola-abortada") == 1);
  // La corrida sigue cerrando: no se soltó sin ver el cierre.
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("valve_closed"));
}

TEST_CASE("riego: reanudar una pausa con la bomba bloqueada por un cierre en espera no abre la zona ni descuenta tiempo") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 60 * 1000));
  sim.run_until(10 * H + 5);
  CHECK(sim.room.pause_irrigation(sim.ms()));
  sim.run_until(10 * H + 10);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("paused"));
  sim.room.manual(kZona2, true, sim.ms(), 0);
  sim.run_until(10 * H + 13);
  sim.room.manual(kBomba, true, sim.ms(), 0);
  sim.run_until(10 * H + 16);
  sim.room.manual(kZona2, false, sim.ms(), 0);
  // La bomba obedece, pero informa su OFF recién a los 20 s: la zona 2 espera, y la pausa se reanuda en medio.
  const int64_t t_off = sim.s;
  for (int i = 0; i < 18; ++i) {
    sim.s += 1;
    if (sim.s == t_off + 3) CHECK(sim.room.resume_irrigation());
    tick(sim);
    sim.applied_commands = sim.io.sent.size();
    for (const char *out : {kZona, kZona2}) ver(sim, out, sim.io.to(out).back().on);
    ver(sim, kBomba, true);
  }
  // Con la bomba bloqueada la zona 1 no abre y el tiempo pausado no corre.
  CHECK(!sim.io.to(kZona).back().on);
  CHECK(std::string(sim.room.irrigation().stage()) != "pumping");
  CHECK(std::string(sim.room.irrigation().stage()) != "valve_open");
  CHECK(!sim.room.irrigation().runs().empty() && !sim.room.irrigation().runs().front().completed);
  // La bomba confirma su OFF: la zona 2 cierra y la reanudación sigue, con el tiempo que quedaba.
  ver(sim, kBomba, false);
  sim.run_until(t_off + 40);
  CHECK(!sim.io.to(kZona2).back().on);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pumping"));
  CHECK(sim.io.to(kZona).back().on);
  CHECK(sim.io.to(kBomba).back().on);
  CHECK(!sim.room.irrigation().runs().front().completed);
}

namespace {

// Un turno programado de la zona 1 (dueño RULE) de 3 min, y una regla horaria que al minuto 1 apaga su válvula con plazo.
RoomConfig cuarto_con_regla_que_corta_la_zona() {
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 180.0f, 0, 120)};
  Rule regla;
  regla.id = "corta";
  regla.trigger.kind = TriggerKind::TIME_OF_DAY;
  regla.trigger.minute_of_day = 1;
  Action accion;
  accion.kind = ActionKind::SWITCH;
  accion.output = kZona;
  accion.on = false;
  accion.duration_ms = 10 * 60 * 1000;
  regla.actions = {accion};
  cfg.rules = {regla};
  return cfg;
}

}  // namespace

TEST_CASE("riego: el OFF de la válvula que bombea vale para cualquier dueño: una regla la cierra con la bomba primero") {
  Sim sim;
  sim.room.configure(cuarto_con_regla_que_corta_la_zona());
  luz_horaria(sim.room, 0, 600);
  sim.start_at(0);
  sim.room.manual(kZona, true, sim.ms(), 150 * 1000);
  sim.run_until(59);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pumping"));
  sim.run_until(149);
  CHECK(sim.when(kBomba, false) < 0);
  CHECK(sim.io.to(kZona).back().on);
  const size_t avisos = sim.notifier.texts.size();
  sim.run_until(200);
  const int64_t bomba = sim.when(kBomba, false);
  const int64_t zona = sim.when(kZona, false);
  CHECK_EQ(bomba, 150);
  // El OFF de regla corta el riego, conserva su causa y cierra la válvula después de apagar la bomba.
  CHECK(sim.cause_of(kBomba, false).find("bomba sin válvula abierta") == std::string::npos);
  CHECK(zona > bomba);
  CHECK_EQ(sim.room.irrigation().runs().front().cut, std::string("regla:corta"));
  CHECK_EQ(sim.notifier.texts.size(), avisos);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("idle"));
}

TEST_CASE("riego: un pedido nuevo con la corrida trabada en valve_closed tras el aborto no queda en cola rancio") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  sim.s = 10 * H;
  CHECK(sim.room.irrigate_manual(1, 20 * 1000));
  CHECK(sim.room.irrigate_manual(2, 20 * 1000));
  int64_t abortada = -1;
  for (int i = 0; i < 120 && abortada < 0; ++i) {
    tick(sim);
    equipos(sim, false);
    ver(sim, kZona, true);  // la válvula 1 nunca informa su cierre
    if (sim.room.alerts().active().count("riego-cola-abortada") != 0) abortada = sim.s;
    sim.s += 1;
  }
  CHECK(abortada > 0);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("valve_closed"));
  // Trabada: un pedido nuevo se aborta también (no se acepta para siempre).
  sim.room.irrigate_manual(2, 20 * 1000);
  for (int i = 0; i < 3; ++i) {
    sim.s += 1;
    ver(sim, kZona, true);
    tick(sim);
  }
  CHECK_EQ(sim.room.irrigation().queued(), static_cast<size_t>(0));
  // La válvula vuelve a informar cerrada: la corrida termina y no arranca un pedido rancio.
  for (int i = 0; i < 5; ++i) {
    sim.s += 1;
    equipos(sim, false);
    tick(sim);
  }
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("idle"));
  CHECK(sim.io.to(kZona2).empty());
}

TEST_CASE("riego: si la recuperación vence sin bomba confirmada, la reanudación pendiente se cancela con aviso") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.irrigation.confirm_timeout_ms = 5000;
  sim.room.configure(cfg);
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 60 * 1000));
  sim.run_until(10 * H + 5);
  CHECK(sim.room.pause_irrigation(sim.ms()));
  sim.run_until(10 * H + 10);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("paused"));
  sim.room.manual(kZona2, true, sim.ms(), 0);
  sim.run_until(10 * H + 13);
  sim.room.manual(kBomba, true, sim.ms(), 0);
  sim.run_until(10 * H + 16);
  sim.room.manual(kZona2, false, sim.ms(), 0);
  // La bomba es sorda: ignora su OFF y sigue informando ON. Se pide reanudar con el cierre en espera.
  const int64_t t_off = sim.s;
  for (int i = 0; i < 120; ++i) {
    sim.s += 1;
    if (sim.s == t_off + 3) CHECK(sim.room.resume_irrigation());
    tick(sim);
    sim.applied_commands = sim.io.sent.size();
    for (const char *out : {kZona, kZona2}) ver(sim, out, sim.io.to(out).back().on);
    ver(sim, kBomba, true);
  }
  // Vencida la espera sin la bomba confirmada: la reanudación se cancela con aviso y la corrida sigue en pausa.
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("paused"));
  CHECK(sim.room.alerts().active().count("riego-reanudacion-cancelada") == 1);
  CHECK(!sim.io.to(kZona).back().on);
  CHECK(!sim.room.irrigation().runs().empty() && !sim.room.irrigation().runs().front().completed);
}

TEST_CASE("riego: el OFF manual que paró la válvula bombeando se suelta al verla cerrada: el turno siguiente de la zona abre") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(2, 60.0f, 0, 3)};
  sim.room.configure(cfg);
  luz_horaria(sim.room, 0, 600);
  sim.start_at(0);
  sim.run_until(20);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pumping"));
  sim.room.manual(kZona, false, sim.ms(), 0);
  sim.run_until(400);
  const auto &corridas = sim.room.irrigation().runs();
  CHECK_EQ(corridas.size(), static_cast<size_t>(2));
  CHECK(corridas.size() == 2 && corridas[0].interrupted && !corridas[0].completed);
  CHECK(corridas.size() == 2 && corridas[1].completed);
  CHECK(sim.room.alerts().active().count("riego-plazo") == 0);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("idle"));
}

TEST_CASE("riego: la reapertura de un cierre en espera sale en el tick en que se ve la válvula cerrada") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  const auto r = valvula_que_cierra_sola(sim, true);
  CHECK(r.cerro > 0);
  CHECK(r.reenvio > r.cerro);
  // El reenvío se ve en la vuelta siguiente al tick que vio la válvula cerrada: sin esperar kResendAfterMs.
  CHECK(r.reenvio - r.cerro <= 1);
}

TEST_CASE("riego: un OFF manual de la válvula que bombea, con la bomba confirmando a tiempo, no avisa por Telegram") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 10 * 60 * 1000));
  sim.run_until(10 * H + 5);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pumping"));
  const size_t avisos = sim.notifier.texts.size();
  const size_t historial = sim.room.alerts().history().size();
  sim.room.manual(kZona, false, sim.ms(), 0);
  sim.run_until(10 * H + 20);
  CHECK(!sim.io.to(kZona).back().on);
  CHECK(!sim.io.to(kBomba).back().on);
  CHECK_EQ(sim.notifier.texts.size(), avisos);
  CHECK_EQ(sim.room.alerts().history().size(), historial);
}

TEST_CASE("riego: un OFF manual de la válvula que bombea avisa sólo al vencer el plazo de la bomba") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  hasta_bombeo(sim, 10 * 60 * 1000);
  const int64_t tope = sim.s + sim.io.to(kBomba).front().hw_max_s + kGracia;
  const size_t avisos = sim.notifier.texts.size();
  sim.room.manual(kZona, false, sim.ms(), 0);
  avanzar_sin_confirmar_bomba(sim, tope - 1, true);
  CHECK(sim.io.to(kZona).back().on);
  CHECK_EQ(sim.notifier.texts.size(), avisos);
  avanzar_sin_confirmar_bomba(sim, tope, true);
  CHECK(!sim.io.to(kZona).back().on);
  CHECK(tiene_aviso_cierre(sim.room));
  CHECK(sim.notifier.texts.size() > avisos);
}
