// Programa de riego por zona dentro de Room: turnos de la luz horaria, dedupe por día y reinicio.
#include <set>
#include <string>

#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

namespace {

const char *const kZona = "riego1/zona1";
const char *const kBomba = "riego1/bomba";

// Zona 1 con `count` riegos de `seconds` s: el primero `start_min` después de prender la luz, cada `every_min`.
ZoneProgram zona_con_turnos(int count, float seconds, int start_min, int every_min) {
  ZoneProgram z;
  z.enabled = true;
  z.blocks = {ProgramBlock{count, seconds, start_min, every_min}};
  return z;
}

// Fase activa con la luz prendida desde `on_minute` durante `minutes_on` minutos.
void luz_horaria(Room &room, int32_t on_minute, int32_t minutes_on) {
  PhaseTable table;
  Phase phase = table.active();
  phase.lights_on_minute = on_minute;
  phase.light_minutes = minutes_on;
  table.upsert(phase);
  room.set_phases(table, cptest::at_second(0), 0);
}

// Store de marcas de riego compartido entre reinicios: ALLOW la primera vez por (día, turno), después ALREADY_STARTED.
class PersistentIo : public cptest::FakeIo {
 public:
  explicit PersistentIo(std::set<std::string> *started) : started_(started) {}
  IrrigationAdmission admit_irrigation(const std::string &slot, int32_t day) override {
    const std::string key = std::to_string(day) + "|" + slot;
    return this->started_->insert(key).second ? IrrigationAdmission::ALLOW : IrrigationAdmission::ALREADY_STARTED;
  }

 private:
  std::set<std::string> *started_;
};

// Una sala armada como lo arma Master: el store sobrevive al reinicio, la RAM no.
struct Cuarto {
  Cuarto(std::set<std::string> *store, const RoomConfig &cfg) : io(store), room(&io, &notifier, &log) {
    room.configure(cfg);
    luz_horaria(room, 8 * 60, 600);
  }
  PersistentIo io;
  cptest::FakeNotifier notifier;
  cptest::FakeLog log;
  Room room;
  size_t applied{0};

  // Corre ticks de `from` a `to` (segundos desde el día 0); los actuadores confirman cada orden, como Sim.
  void run(int64_t from, int64_t to) {
    for (int64_t s = from; s <= to; ++s) {
      const WallTime wall = cptest::at_second(s);
      const auto now_ms = static_cast<uint32_t>(s * 1000);
      room.tick(wall, now_ms);
      while (this->applied < this->io.sent.size()) {
        const auto &cmd = this->io.sent[this->applied++];
        if (cmd.kind == cp::CommandKind::SWITCH) room.on_device_state(cmd.output, cmd.on, wall, now_ms);
      }
      auto outputs = room.config().irrigation.zone_valves;
      outputs.push_back(room.config().irrigation.pump);
      for (const auto &out : outputs) {
        const auto commands = this->io.to(out);
        if (!commands.empty()) room.on_device_state(out, commands.back().on, wall, now_ms);
      }
    }
  }
};

}  // namespace

TEST_CASE("programa por fase: cambio manual al mediodia conserva turno y usa pulsos nuevos") {
  Sim sim;
  auto cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 5, 240, 2)};
  cfg.programs_by_phase = true;
  cfg.phase_programs["flora"] = {zona_con_turnos(2, 7, 240, 2)};
  sim.room.configure(cfg);
  luz_horaria(sim.room, 480, 600);
  auto phases = sim.room.phases();
  auto flora = *phases.find("flora");
  flora.lights_on_minute = 480; flora.light_minutes = 600;
  CHECK(phases.upsert(flora));
  sim.room.set_phases(phases);
  sim.start_at(12 * H - M);
  sim.run_until(12 * H + 30);
  CHECK(sim.room.set_phase("flora", sim.wall(), sim.ms()));
  // Reconfigurar tampoco debe vaciar la identidad de los turnos del día.
  sim.room.configure(cfg);
  sim.run_until(12 * H + 3 * M);
  CHECK_EQ(sim.io.to(kZona).size(), 4U);
  CHECK_EQ(sim.when(kBomba, false, 0) - sim.when(kBomba, true, 0), 5);
  CHECK_EQ(sim.when(kBomba, false, 1) - sim.when(kBomba, true, 1), 7);
  CHECK_EQ(sim.when(kZona, true, 1), 12 * H + 2 * M);
  CHECK_EQ(sim.room.program_today().size(), 2U);
}

TEST_CASE("programa por fase: fallback solo sin propio y apagado vuelve al general") {
  for (int mode = 0; mode < 3; ++mode) {
    Sim sim;
    auto cfg = cptest::irrigation_room();
    cfg.programs = {zona_con_turnos(1, 5, 0, 1)};
    cfg.programs_by_phase = mode != 2;
    if (mode != 0) cfg.phase_programs["vege"] = {ZoneProgram{}};
    sim.room.configure(cfg);
    luz_horaria(sim.room, 480, 600);
    sim.start_at(8 * H - M); sim.run_until(8 * H + M);
    CHECK_EQ(sim.io.to(kZona).size(), mode == 1 ? 0U : 2U);
    CHECK_EQ(sim.room.program_today().size(), mode == 1 ? 0U : 1U);
  }
}

TEST_CASE("programa por fase: cambiar fase y reiniciar no evita admision persistente del turno") {
  std::set<std::string> store;
  auto cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 5, 240, 1)};
  cfg.programs_by_phase = true;
  cfg.phase_programs["flora"] = {zona_con_turnos(1, 9, 240, 1)};
  Cuarto before(&store, cfg);
  before.run(12 * H - M, 12 * H + 20);
  CHECK_EQ(before.io.to(kZona).size(), 2U);
  Cuarto reboot(&store, cfg);
  auto phases = reboot.room.phases();
  auto flora = *phases.find("flora"); flora.lights_on_minute = 480; flora.light_minutes = 600;
  CHECK(phases.upsert(flora)); reboot.room.set_phases(phases);
  CHECK(reboot.room.set_phase("flora", cptest::at_second(12 * H + 30), 1000));
  reboot.room.restore_program_runs(cptest::at_second(12 * H + 30), {{1, 720}});
  reboot.run(12 * H + 30, 12 * H + 90);
  CHECK(reboot.io.to(kZona).empty());
  CHECK_EQ(store.size(), 1U);
  const auto today = reboot.room.program_today();
  CHECK_EQ(today.size(), 1U);
  // La marca persistida prueba el arranque, no que la corrida haya terminado antes del reinicio.
  if (!today.empty()) CHECK(today[0].state == "parado");
  reboot.run(36 * H - M, 36 * H + 30);
  CHECK_EQ(reboot.io.to(kZona).size(), 2U);  // el mismo slot sí puede correr al día siguiente
  CHECK_EQ(store.size(), 2U);
}

TEST_CASE("programa: riega una vez a las 08:00 y el turno queda hecho") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 0, 120)};
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 600);
  sim.start_at(7 * H + 59 * M);
  sim.run_until(8 * H + 2 * M);

  const int64_t on = sim.when(kZona, true);
  CHECK(on >= 8 * H && on <= 8 * H + 1);
  CHECK_EQ(sim.when(kBomba, false) - sim.when(kBomba, true), 20);  // la duración se mide en la bomba: la válvula abre antes y cierra después
  CHECK_EQ(sim.io.to(kZona).size(), 2U);

  const auto today = sim.room.program_today();
  CHECK_EQ(today.size(), 1U);
  if (!today.empty()) {
    CHECK_EQ(today[0].zone, 1);
    CHECK_EQ(today[0].minute, 480U);
    CHECK(today[0].state == "hecho");
  }
}

TEST_CASE("programa: dos turnos a 1 min de 20 s corren los dos") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(2, 20.0f, 0, 1)};
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 600);
  sim.start_at(7 * H + 59 * M);
  sim.run_until(8 * H + 5 * M);

  CHECK_EQ(sim.io.to(kZona).size(), 4U);
  const int64_t on1 = sim.when(kZona, true, 0);
  const int64_t on2 = sim.when(kZona, true, 1);
  CHECK(on1 >= 8 * H && on1 <= 8 * H + 1);
  CHECK(on2 >= 8 * H + M && on2 <= 8 * H + M + 1);
  CHECK_EQ(sim.when(kBomba, false, 0) - sim.when(kBomba, true, 0), 20);
  CHECK_EQ(sim.when(kBomba, false, 1) - sim.when(kBomba, true, 1), 20);
}

TEST_CASE("programa: con luz por sensor no riega y lo dice") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.light_mode = LightMode::SENSOR;
  cfg.programs = {zona_con_turnos(4, 120.0f, 0, 120)};
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 600);
  sim.start_at(7 * H + 59 * M);
  sim.run_until(9 * H);

  CHECK(sim.io.to(kZona).empty());
  CHECK(sim.room.program_today().empty());
  CHECK(sim.room.program_note() == "Las luces van por sensor: el programa no riega");
}

TEST_CASE("programa: un turno fuera de la luz no se crea") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 180, 120)};  // 11:00; la luz va de 08:00 a 10:00
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 120);
  sim.start_at(7 * H + 59 * M);
  sim.run_until(12 * H);

  CHECK(sim.io.to(kZona).empty());
  CHECK(sim.room.program_today().empty());
  CHECK(sim.room.program_note().empty());
}

TEST_CASE("programa: un turno que todavía no llegó figura como pendiente y no tiene corrida en el journal") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 0, 120)};
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 600);
  sim.start_at(7 * H);
  sim.run_until(7 * H + 5 * M);

  const auto today = sim.room.program_today();
  CHECK_EQ(today.size(), 1U);
  if (!today.empty()) {
    CHECK(today[0].state == "pendiente");
    CHECK_EQ(today[0].minute, 480U);
  }
  CHECK(sim.room.irrigation().runs().empty());
}

TEST_CASE("programa: tras reinicio con el mismo store no vuelve a regar el turno") {
  std::set<std::string> store;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 0, 120)};

  Cuarto antes(&store, cfg);
  antes.run(7 * H + 59 * M, 8 * H + 2 * M);
  CHECK_EQ(antes.io.to(kZona).size(), 2U);

  Cuarto despues(&store, cfg);  // reinicio: Room nuevo, RAM vacía, mismo store
  despues.run(7 * H + 59 * M, 8 * H + 5 * M);
  CHECK(despues.io.to(kZona).empty());
}

TEST_CASE("programa: el turno de las 23:59 no vuelve a correr en la gracia del día nuevo") {
  // Luz 23:00 a 01:00; el turno de las 23:59 corre y su marca queda con el día de ayer.
  std::set<std::string> store;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 59, 120)};
  Cuarto cuarto(&store, cfg);
  luz_horaria(cuarto.room, 23 * 60, 120);
  cuarto.run(23 * H + 58 * M, 24 * H + 1 * M);
  int ons = 0;
  for (const auto &cmd : cuarto.io.to(kZona))
    if (cmd.on) ++ons;
  CHECK_EQ(ons, 1);
}

TEST_CASE("programa: el turno de las 23:59 corre a su hora también las noches siguientes") {
  std::set<std::string> store;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 59, 120)};
  Cuarto cuarto(&store, cfg);
  luz_horaria(cuarto.room, 23 * 60, 120);
  cuarto.run(23 * H + 58 * M, 24 * H + 3 * M);
  cuarto.run(47 * H + 58 * M, 48 * H - 10);
  int ons = 0;
  for (const auto &cmd : cuarto.io.to(kZona))
    if (cmd.on) ++ons;
  CHECK_EQ(ons, 2);
}

TEST_CASE("programa: el turno de las 23:59 que no corrió se recupera en la gracia del día nuevo") {
  std::set<std::string> store;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 20.0f, 59, 120)};
  Cuarto cuarto(&store, cfg);
  luz_horaria(cuarto.room, 23 * 60, 120);
  cuarto.run(24 * H, 24 * H + 1 * M);
  int ons = 0;
  for (const auto &cmd : cuarto.io.to(kZona))
    if (cmd.on) ++ons;
  CHECK_EQ(ons, 1);
}

TEST_CASE("programa: un turno que cae con la zona en curso se difiere y corre al quedar libre") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(2, 90.0f, 0, 1)};  // el segundo llega a 1 min, con el primero aún regando
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 600);
  sim.start_at(7 * H + 59 * M);
  sim.run_until(8 * H + 6 * M);

  CHECK_EQ(sim.io.to(kZona).size(), 4U);
  const int64_t off1 = sim.when(kZona, false, 0);
  const int64_t on2 = sim.when(kZona, true, 1);
  CHECK_EQ(sim.when(kBomba, false, 0) - sim.when(kBomba, true, 0), 90);
  CHECK(on2 >= off1 && on2 <= off1 + 2);
  CHECK_EQ(sim.when(kBomba, false, 1) - sim.when(kBomba, true, 1), 90);
}

// Avisos «Riego en pausa hace 1 h» que salieron por el notificador.
size_t avisos_de_pausa(const cptest::FakeNotifier &notifier) {
  size_t n = 0;
  for (const auto &text : notifier.texts)
    if (text.find("Riego en pausa hace 1 h") != std::string::npos) ++n;
  return n;
}

TEST_CASE("programa: un turno que vence con el riego en pausa se saltea y no queda en cola") {
  Sim sim;
  RoomConfig cfg = cptest::irrigation_room();
  cfg.programs = {zona_con_turnos(1, 60.0f, 2, 1)};  // turno a las 08:02 en zona 1
  sim.room.configure(cfg);
  luz_horaria(sim.room, 8 * 60, 600);
  sim.start_at(7 * H + 59 * M);
  CHECK(sim.room.irrigate_manual(2, 10 * M * 1000));  // zona 2 a mano, en curso al pausar
  sim.run_until(8 * H + M);
  CHECK(sim.room.pause_irrigation(sim.ms()));
  sim.run_until(8 * H + 3 * M);  // el turno de las 08:02 vence con la pausa puesta
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("paused"));
  CHECK_EQ(sim.room.irrigation().queued(), 0U);
  const auto hoy = sim.room.program_today();
  CHECK_EQ(hoy.size(), 1U);
  CHECK_EQ(hoy.empty() ? std::string() : hoy[0].state, std::string("salteado: pausa"));

  CHECK(sim.room.resume_irrigation());
  sim.run_until(8 * H + 30 * M);
  CHECK_EQ(sim.io.to(kZona).size(), 0U);  // al reanudar la zona 1 no riega
}

TEST_CASE("riego: pausa de una hora avisa una sola vez por pausa") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 200 * M * 1000));
  sim.run_until(9 * H + M);
  CHECK(sim.room.pause_irrigation(sim.ms()));
  sim.run_until(10 * H);
  CHECK_EQ(avisos_de_pausa(sim.notifier), 0U);  // 59 min: todavía no
  sim.run_until(10 * H + 5 * M);
  CHECK_EQ(avisos_de_pausa(sim.notifier), 1U);  // pasó la hora en pausa
  sim.run_until(11 * H);
  CHECK_EQ(avisos_de_pausa(sim.notifier), 1U);  // no repite dentro de la misma pausa
  CHECK(sim.room.resume_irrigation());
  sim.run_until(11 * H + 5 * M);
  CHECK(sim.room.pause_irrigation(sim.ms()));
  sim.run_until(12 * H + 10 * M);
  CHECK_EQ(avisos_de_pausa(sim.notifier), 2U);  // pausa nueva, aviso nuevo
}
