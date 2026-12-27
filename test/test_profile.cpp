#include <cmath>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "profile.h"

using namespace cp;
using cptest::at_second;

namespace {

constexpr int64_t H = 3600;
constexpr int64_t D = 86400;

// Nodo con dos salidas: el deshumidificador prende de 10:00 a 10:05 cada franja (1/3) y el riego 06:00-06:15.
struct Node {
  Profile profile{{"deshumidificador", "bomba"}};
  NodeBackup backup{&profile};
  std::vector<bool> states{false, false};
  std::vector<BackupCommand> last;

  static std::vector<bool> master_says(int64_t second) {
    const int64_t sod = second % D;
    const bool deshumidificador = sod >= 10 * H && sod < 12 * H && (sod % 900) < 300;
    const bool bomba = sod >= 6 * H && sod < 6 * H + 900;
    return {deshumidificador, bomba};
  }

  // Corre segundo a segundo. Con master vivo late cada 30 s y el master pone las salidas.
  void run(int64_t from, int64_t to, bool master_alive, bool time_valid = true) {
    for (int64_t s = from; s < to; s++) {
      const uint32_t ms = static_cast<uint32_t>(s * 1000);
      if (master_alive) {
        if (s % 30 == 0)
          this->backup.heartbeat(ms);
        this->states = master_says(s);
      }
      const WallTime w = time_valid ? at_second(s) : cptest::no_time();
      this->last = this->backup.tick(w, ms, this->states);
      for (const auto &c : this->last)
        this->states[c.output] = c.on;
    }
  }
};

}  // namespace

TEST_CASE("perfil: graba por franja de 15 min, 2 días") {
  Node node;
  node.run(0, 2 * D, true);
  const int32_t slot_day2_1000 = absolute_slot(at_second(2 * D + 10 * H));
  CHECK_NEAR(node.profile.fraction(0, slot_day2_1000), 1.0 / 3.0, 1e-3);
  CHECK_NEAR(node.profile.fraction(1, slot_day2_1000), 0.0, 1e-9);
  const int32_t slot_day2_0600 = absolute_slot(at_second(2 * D + 6 * H));
  CHECK_NEAR(node.profile.fraction(1, slot_day2_0600), 1.0, 1e-3);
  CHECK_NEAR(node.profile.fraction(0, absolute_slot(at_second(2 * D + 13 * H))), 0.0, 1e-9);
  // Sin nada en los dos días anteriores vale el último día grabado, sin límite.
  CHECK_NEAR(node.profile.fraction(0, absolute_slot(at_second(5 * D + 10 * H))), 1.0 / 3.0, 1e-3);
  CHECK_NEAR(node.profile.fraction(1, absolute_slot(at_second(400 * D + 6 * H))), 1.0, 1e-3);
  // Lo grabado después de esa franja no es su historia: al día 0 no lo antecede ninguno.
  CHECK(node.profile.fraction(0, absolute_slot(at_second(10 * H))) < 0.0f);
}

TEST_CASE("respaldo: sin latido 180 s repite la fracción de la franja") {
  Node node;
  node.run(0, 2 * D + 9 * H, true);
  // El master se cae a las 09:00 del día 2; su último latido fue a las 08:59:30.
  const int64_t last_hb = 2 * D + 9 * H - 30;
  node.run(2 * D + 9 * H, last_hb + 180, false);
  CHECK(node.backup.mode() == NodeMode::NORMAL);  // 179 s sin latido
  node.run(last_hb + 180, 2 * D + 10 * H, false);
  CHECK(node.backup.mode() == NodeMode::BACKUP);

  // 10:00-10:15: prende al inicio de la franja por 1/3 (300 s) y apaga.
  int on_seconds = 0;
  for (int64_t s = 2 * D + 10 * H; s < 2 * D + 10 * H + 900; s++) {
    node.run(s, s + 1, false);
    on_seconds += node.states[0] ? 1 : 0;
  }
  CHECK_EQ(on_seconds, 300);
  CHECK(!node.states[1]);

  // 06:00 del día siguiente, sin master: la bomba repite su franja entera.
  node.run(2 * D + 10 * H + 900, 3 * D + 6 * H + 60, false);
  CHECK(node.states[1]);
}

TEST_CASE("perfil: lo que figura prendido sin confirmar no se graba") {
  for (const bool confirmed : {true, false}) {
    Node node;
    for (int64_t s = 0; s < 900; s++) {
      node.backup.heartbeat(static_cast<uint32_t>(s * 1000));
      node.backup.tick(at_second(s), static_cast<uint32_t>(s * 1000), {true, true}, confirmed);
    }
    const float ayer = node.profile.fraction(0, absolute_slot(at_second(D)));
    CHECK(confirmed ? ayer == 1.0f : ayer < 0.0f);
  }
}

TEST_CASE("perfil: con el tick real, cada poco más de un segundo, las franjas valen y se repiten") {
  // El loop del nodo no cae justo en cada segundo: el tick llega cada 1008 ms.
  constexpr int64_t kPaso = 1008;
  Node node;
  int64_t ms = 0;
  for (; ms < 2 * D * 1000; ms += kPaso) {
    node.backup.heartbeat(static_cast<uint32_t>(ms));
    node.states = Node::master_says(ms / 1000);
    node.backup.tick(at_second(ms / 1000), static_cast<uint32_t>(ms), node.states);
  }
  CHECK_NEAR(node.profile.fraction(0, absolute_slot(at_second(2 * D + 10 * H))), 1.0 / 3.0, 5e-3);
  CHECK_NEAR(node.profile.fraction(1, absolute_slot(at_second(2 * D + 6 * H))), 1.0, 1e-6);
  CHECK_NEAR(node.profile.average_duty(1), 1.0 / 96.0, 1e-4);
  // Sin master desde la medianoche: a las 06:00 la bomba repite su franja entera, y nada más.
  int64_t en_franja = 0, fuera = 0;
  for (; ms < (2 * D + 8 * H) * 1000; ms += kPaso) {
    for (const auto &c : node.backup.tick(at_second(ms / 1000), static_cast<uint32_t>(ms), node.states))
      node.states[c.output] = c.on;
    const int64_t sod = ms / 1000 - 2 * D;
    if (node.states[1])
      (sod >= 6 * H && sod < 6 * H + 900 ? en_franja : fuera) += kPaso;
  }
  CHECK_NEAR(static_cast<double>(en_franja) / 1000.0, 900.0, 3.0);
  CHECK_EQ(fuera, 0);
}

TEST_CASE("perfil: una franja vale desde 855 s observados y se normaliza por lo observado") {
  Profile p({"bomba"});
  const int32_t manana = absolute_slot(at_second(D));
  for (int64_t s = 0; s < 854; s++)
    p.record(at_second(s), {s < 427}, 1);
  CHECK(p.fraction(0, manana) < 0.0f);
  CHECK(p.average_duty(0) < 0.0f);
  p.record(at_second(854), {true}, 1);
  CHECK_NEAR(p.fraction(0, manana), 428.0 / 855.0, 1e-6);
  CHECK_NEAR(p.average_duty(0), 428.0 / 855.0, 1e-6);
}

TEST_CASE("perfil: un hueco largo entre ticks no se da por observado") {
  Node node;
  const auto tick = [&](int64_t s) {
    node.backup.heartbeat(static_cast<uint32_t>(s * 1000));
    node.backup.tick(at_second(s), static_cast<uint32_t>(s * 1000), {true, true});
  };
  for (int64_t s = 0; s <= 600; s++)
    tick(s);
  tick(899);  // 299 s sin mirar
  CHECK(node.profile.fraction(0, absolute_slot(at_second(D))) < 0.0f);
}

TEST_CASE("respaldo: una salida que obedece tarde no cuenta como tocada a mano") {
  // El compresor espera su mínimo apagado: prende 120 s después de la orden y apaga enseguida.
  Node node;
  node.run(0, 2 * D + 9 * H, true);
  const int64_t inicio = 2 * D + 10 * H;
  int64_t pedida = -1;
  int prendida_s = 0;
  for (int64_t s = 2 * D + 9 * H; s < inicio + 900; s++) {
    for (const auto &c : node.backup.tick(at_second(s), static_cast<uint32_t>(s * 1000), node.states)) {
      if (c.output != 0) continue;
      if (c.on && pedida < 0) pedida = s;
      if (!c.on) { pedida = -1; node.states[0] = false; }
    }
    if (pedida >= 0 && s - pedida >= 120) node.states[0] = true;
    if (s >= inicio) prendida_s += node.states[0] ? 1 : 0;
  }
  CHECK_EQ(prendida_s, 180);  // de los 120 a los 300 s: el OFF de la fracción sale igual
}

TEST_CASE("respaldo: un corte por protección propia no deja sin mandar el OFF de la fracción") {
  // La salida corta sola a los 60 s y descansa con el pedido puesto: sin el OFF volvería a prender, sola, pasada la
  // fracción (300 s). Con 200 s de descanso está prendida justo al terminar: el OFF sale cuando su tope la corta.
  for (const int64_t descanso : {400, 200}) {
    Node node;
    node.run(0, 2 * D + 9 * H, true);
    const int64_t inicio = 2 * D + 10 * H;
    bool pedida = false;
    int64_t prendio = 0, corto = 0;
    int en_fraccion_s = 0, despues_s = 0;
    for (int64_t s = 2 * D + 9 * H; s < inicio + 900; s++) {
      for (const auto &c : node.backup.tick(at_second(s), static_cast<uint32_t>(s * 1000), node.states)) {
        if (c.output != 0) continue;
        pedida = c.on;
        if (!c.on) node.states[0] = false;
      }
      if (node.states[0] && s - prendio >= 60) {
        node.states[0] = false;
        corto = s;
      } else if (!node.states[0] && pedida && s - corto >= descanso) {
        node.states[0] = true;
        prendio = s;
      }
      if (node.states[0] && s >= inicio) (s < inicio + 300 ? en_fraccion_s : despues_s)++;
    }
    CHECK(!pedida);
    CHECK_EQ(en_fraccion_s, descanso == 400 ? 60 : 100);
    CHECK_EQ(despues_s, descanso == 400 ? 0 : 20);
  }
}

TEST_CASE("respaldo: un toque a mano dura hasta la franja siguiente") {
  Node node;
  node.run(0, 2 * D + 10 * H, true);
  const int64_t inicio = 2 * D + 11 * H;
  node.run(2 * D + 10 * H, inicio + 60, false);
  CHECK(node.states[0]);
  node.states[0] = false;  // alguien la apaga en el nodo
  node.run(inicio + 60, inicio + 900, false);
  CHECK(!node.states[0]);
  node.states[0] = true;  // y no se la apaga la fracción si la vuelve a prender
  node.run(inicio + 899, inicio + 900, false);
  CHECK(node.states[0]);
  node.run(inicio + 900, inicio + 901, false);
  CHECK(node.states[0]);
  node.run(inicio + 901, inicio + 1201, false);
  CHECK(!node.states[0]);
}

TEST_CASE("respaldo: sin ninguna hora, luz y riego quedan apagadas") {
  Node node;
  node.run(0, 2 * D + 10 * H, true);
  node.states = {true, true};
  // Corte de luz: vuelve sin red ni hora y sin hora guardada. Por diseño: luz y riego apagadas.
  NodeBackup cold(&node.profile);
  cold.set_tipos({Tipo::LUZ, Tipo::RIEGO});
  std::vector<bool> states{true, true};
  std::vector<BackupCommand> cmds;
  for (uint32_t ms = 0; ms <= 181000; ms += 1000) {
    cmds = cold.tick(cptest::no_time(), ms, states);
    for (const auto &c : cmds)
      states[c.output] = c.on;
  }
  CHECK(cold.mode() == NodeMode::BACKUP_NO_TIME);
  CHECK(!states[0] && !states[1]);
  // La luz sin plazo tampoco acepta un ON local posterior al corte.
  states[0] = true;
  cmds = cold.tick(cptest::no_time(), 182000, states);
  CHECK_EQ(cmds.size(), 1U);
  if (!cmds.empty()) {
    CHECK_EQ(cmds[0].output, 0U);
    CHECK(!cmds[0].on);
  }
}

TEST_CASE("respaldo: vuelve el latido y sale del respaldo") {
  Node node;
  node.run(0, 2 * D + 9 * H, true);
  node.run(2 * D + 9 * H, 2 * D + 10 * H + 60, false);
  CHECK(node.backup.mode() == NodeMode::BACKUP);
  node.backup.heartbeat(static_cast<uint32_t>((2 * D + 10 * H + 60) * 1000));
  CHECK(node.backup.mode() == NodeMode::NORMAL);
  node.run(2 * D + 10 * H + 61, 2 * D + 10 * H + 120, true);
  CHECK(node.backup.mode() == NodeMode::NORMAL);
  CHECK(node.last.empty());  // en normal el nodo no manda nada: manda el master
}

namespace {

// Segundos prendida de cada salida entre dos segundos, sin master.
std::vector<int> prendida_s(Node &node, int64_t from, int64_t to) {
  std::vector<int> on(node.states.size(), 0);
  for (int64_t s = from; s < to; s++) {
    node.run(s, s + 1, false);
    for (size_t i = 0; i < on.size(); i++)
      on[i] += node.states[i] ? 1 : 0;
  }
  return on;
}

// Reinicio del nodo: queda sólo lo guardado en NVS, con las salidas apagadas.
void reiniciar(Node &node) {
  const std::vector<uint8_t> nvs = node.profile.serialize();
  node.profile = Profile({"deshumidificador", "bomba"});
  CHECK(node.profile.deserialize(nvs.data(), nvs.size()));
  node.backup = NodeBackup(&node.profile);
  node.states = {false, false};
}

}  // namespace

TEST_CASE("respaldo: desde el tercer día sin master sigue repitiendo el último día grabado") {
  Node node;
  node.run(0, 2 * D + 9 * H, true);
  // El master se cae a las 09:00 del día 2. El 5 y el 6 ya no tienen nada grabado 24 ni 48 h antes.
  node.run(2 * D + 9 * H, 5 * D, false);
  for (int64_t dia = 5; dia < 7; dia++) {
    const auto on = prendida_s(node, dia * D, (dia + 1) * D);
    CHECK_NEAR(on[0], 8 * 300, 8);  // 10:00-12:00, un tercio de cada franja
    CHECK_EQ(on[1], 900);           // 06:00-06:15
  }
}

TEST_CASE("respaldo: reiniciar sin master no pisa la historia ni la da por apagada") {
  Node node;
  node.run(0, 2 * D + 9 * H, true);
  const std::vector<uint8_t> antes = node.profile.serialize();
  // Con hora por SNTP: seis arranques seguidos de 170 s cubren una franja entera apagada, sin haber visto al master.
  int64_t s = 4 * D + 10 * H;
  for (int k = 0; k < 6; k++, s += 170) {
    reiniciar(node);
    node.run(s, s + 170, false);
    CHECK(node.backup.mode() == NodeMode::NORMAL);
  }
  CHECK(node.profile.serialize() == antes);
  reiniciar(node);
  node.run(4 * D + 11 * H, 5 * D + 10 * H, false);
  const auto on = prendida_s(node, 5 * D + 10 * H, 5 * D + 12 * H);
  CHECK_NEAR(on[0], 8 * 300, 8);
}

TEST_CASE("perfil: el duty promedio no se pierde si el master volvió un rato y se cayó de nuevo") {
  Node node;
  node.run(0, 2 * D, true);
  const float antes = node.profile.average_duty(0);
  CHECK_NEAR(antes, 8.0 * 300 / D, 1e-4);
  node.run(9 * D + 15 * H, 9 * D + 15 * H + 600, true);
  CHECK_NEAR(node.profile.average_duty(0), antes, 1e-4);
}

// El riego de las 06:00 del día 0; la WiFi se cae, y el master vuelve dos minutos en plena franja. Lo que se ve en ese
// rato (el riego apagado) no alcanza para una franja.
TEST_CASE("respaldo: una vuelta corta del master en la franja del riego no borra el último riego grabado") {
  Node node;
  node.run(0, 12 * H, true);
  int64_t s = 12 * H;
  for (int64_t dia = 1; dia <= 8; dia++) {
    node.run(s, dia * D + 6 * H + 240, false);
    s = dia * D + 6 * H + 240;
    for (const int64_t fin = s + 120; s < fin; s++) {
      if (s % 30 == 0) node.backup.heartbeat(static_cast<uint32_t>(s * 1000));
      node.states = {false, false};
      node.last = node.backup.tick(at_second(s), static_cast<uint32_t>(s * 1000), node.states);
    }
  }
  reiniciar(node);
  node.run(s, 9 * D, false);
  CHECK_EQ(prendida_s(node, 9 * D, 10 * D)[1], 900);
}

namespace {

// Graba en la franja de las 06:00 del día `dia` `s` segundos, los primeros `on` prendida.
void graba(Profile &perfil, int64_t dia, uint32_t s, uint32_t on) {
  if (on > 0) perfil.record(at_second(dia * D + 6 * H), {true}, on);
  if (s > on) perfil.record(at_second(dia * D + 6 * H), {false}, s - on);
}
float a_las_seis(const Profile &perfil, int64_t dia) {
  return perfil.fraction(0, absolute_slot(at_second(dia * D + 6 * H)));
}

}  // namespace

TEST_CASE("perfil: una franja a medias no pisa las completas que se repiten, y una completa nueva sí manda") {
  Profile perfil({"bomba"});
  graba(perfil, 0, 900, 900);
  graba(perfil, 1, 900, 450);
  graba(perfil, 2, 900, 225);
  graba(perfil, 3, 100, 0);
  CHECK_NEAR(a_las_seis(perfil, 3), 0.375, 1e-4);  // el promedio de ayer y anteayer
  for (int64_t dia = 4; dia < 40; dia++) {
    CHECK_NEAR(a_las_seis(perfil, dia), 0.25, 1e-4);
    graba(perfil, dia, 854, 0);
  }
  // En dos ratos completa la franja.
  graba(perfil, 40, 400, 400);
  CHECK_NEAR(a_las_seis(perfil, 41), 0.25, 1e-4);
  graba(perfil, 40, 500, 275);
  CHECK_NEAR(a_las_seis(perfil, 41), 0.75, 1e-4);
  CHECK_NEAR(a_las_seis(perfil, 90), 0.75, 1e-4);
}

TEST_CASE("perfil: lo grabado con una hora futura se pisa antes que lo de ayer") {
  Profile perfil({"bomba"});
  for (int64_t dia = 1000; dia < 1003; dia++) graba(perfil, dia, 900, 0);
  graba(perfil, 10, 900, 900);
  graba(perfil, 11, 900, 450);
  CHECK_NEAR(a_las_seis(perfil, 12), 0.75, 1e-4);
}

TEST_CASE("perfil: si el reloj retrocede a un día ya grabado, sigue en su lugar y no pisa otro") {
  Profile perfil({"bomba"});
  for (int64_t dia = 3; dia < 6; dia++) graba(perfil, dia, 900, 0);
  graba(perfil, 6, 100, 0);  // a medias: desde acá los días no caen en día % 3
  graba(perfil, 7, 900, 0);
  graba(perfil, 8, 900, 900);
  graba(perfil, 9, 900, 0);
  graba(perfil, 8, 100, 100);
  CHECK_NEAR(a_las_seis(perfil, 10), 0.5, 1e-4);
}

// Los bytes que guarda un nodo grabado antes: cada día en su lugar fijo (día % 3).
TEST_CASE("perfil: lee el de un nodo ya grabado, lo vuelve a guardar igual y sigue desde ahí") {
  constexpr int kFranja = 24;  // 06:00
  std::vector<uint8_t> blob{'G', 'M', 'P', 1, 900 & 0xFF, 900 >> 8, 288 & 0xFF, 288 >> 8, 1};
  const auto pone = [&blob](uint32_t v, int bytes) {
    for (int i = 0; i < bytes; i++) blob.push_back(static_cast<uint8_t>(v >> (8 * i)));
  };
  const int dias[3] = {102, 100, 101};  // en los lugares 0, 1 y 2
  for (int i = 0; i < 288; i++) pone(static_cast<uint32_t>(dias[i / 96] * 96 + i % 96), 4);
  for (int i = 0; i < 288; i++) pone(900, 2);
  uint32_t hash = 2166136261U;
  for (const char c : std::string("bomba")) hash = (hash ^ static_cast<uint8_t>(c)) * 16777619U;
  pone(hash, 4);
  for (int i = 0; i < 288; i++) pone(i % 96 != kFranja ? 0 : i / 96 == 0 ? 900 : i / 96 == 1 ? 90 : 450, 2);
  CHECK_EQ(blob.size(), 2317U);

  Profile perfil({"bomba"});
  CHECK(perfil.deserialize(blob.data(), blob.size()));
  CHECK_NEAR(a_las_seis(perfil, 103), 0.75, 1e-4);  // los días 101 y 102
  CHECK_NEAR(a_las_seis(perfil, 200), 1.0, 1e-4);   // el último
  CHECK(perfil.serialize() == blob);
  for (int64_t dia = 103; dia < 110; dia++) graba(perfil, dia, 120, 0);
  CHECK_NEAR(a_las_seis(perfil, 110), 1.0, 1e-4);
  CHECK_EQ(perfil.serialize().size(), blob.size());
}

TEST_CASE("respaldo: no graba su propia repetición") {
  Node node;
  node.run(0, 2 * D, true);
  node.run(2 * D, 2 * D + 200, false);  // entra en respaldo
  CHECK(node.backup.mode() == NodeMode::BACKUP);
  const std::vector<uint8_t> before = node.profile.serialize();
  node.run(2 * D + 200, 2 * D + 5 * H, false);  // cinco horas repitiendo
  CHECK(node.profile.serialize() == before);

  // Vuelve el master: el primer minuto (reafirmación) tampoco se graba.
  node.backup.heartbeat(static_cast<uint32_t>((2 * D + 5 * H) * 1000));
  node.states = {true, true};
  for (int64_t s = 2 * D + 5 * H; s < 2 * D + 5 * H + 59; s++)
    node.backup.tick(at_second(s), static_cast<uint32_t>(s * 1000), node.states);
  CHECK(node.profile.serialize() == before);
}

TEST_CASE("respaldo: un nodo recién flasheado y sin confirmar no hace nada raro") {
  // §10: arranca sin perfil, con hora (SNTP de internet) y el master nunca le late porque no lo dio
  // de alta. A los 180 s entra en respaldo y, sin nada grabado, deja todo apagado.
  Profile empty({"rele1", "rele2"});
  NodeBackup backup(&empty);
  std::vector<bool> states{false, true};  // alguien prendió el relé 2 desde la web del nodo
  std::vector<BackupCommand> cmds;
  for (int64_t s = 12 * H; s < 12 * H + 179; s++)
    CHECK(backup.tick(at_second(s), static_cast<uint32_t>((s - 12 * H) * 1000), states).empty());
  cmds = backup.tick(at_second(12 * H + 180), 180000, states);
  CHECK(backup.mode() == NodeMode::BACKUP);
  CHECK_EQ(cmds.size(), 2U);
  for (const auto &c : cmds)
    CHECK(!c.on);
}

TEST_CASE("respaldo: la vuelta de millis no lo saca solo del respaldo (T22)") {
  Node node;
  node.run(0, 2 * D + 9 * H, true);
  node.run(2 * D + 9 * H, 2 * D + 9 * H + 200, false);
  CHECK(node.backup.mode() == NodeMode::BACKUP);
  // 49,7 días después millis vale lo mismo que en el último latido: sigue en respaldo.
  const uint32_t last_hb_ms = static_cast<uint32_t>((2 * D + 9 * H - 1) / 30 * 30 * 1000);
  node.backup.tick(at_second(52 * D), last_hb_ms + 1000, node.states);
  CHECK(node.backup.mode() == NodeMode::BACKUP);
}

TEST_CASE("perfil: la serialización versionada ida y vuelta da lo mismo") {
  Node node;
  node.run(0, 2 * D + 3 * H, true);
  const std::vector<uint8_t> blob = node.profile.serialize();
  Profile copy({"deshumidificador", "bomba"});
  CHECK(copy.deserialize(blob.data(), blob.size()));
  CHECK(copy == node.profile);
  CHECK(copy.serialize() == blob);

  // Otra receta: una salida nueva arranca vacía y la que ya no existe se descarta.
  Profile other({"bomba", "extractor"});
  CHECK(other.deserialize(blob.data(), blob.size()));
  const int32_t slot = absolute_slot(at_second(2 * D + 6 * H));
  CHECK_NEAR(other.fraction(0, slot), 1.0, 1e-3);
  CHECK_NEAR(other.fraction(1, slot), 0.0, 1e-9);

  // Basura, versión distinta o blob cortado: no se carga.
  std::vector<uint8_t> bad = blob;
  bad[3] = 99;
  CHECK(!copy.deserialize(bad.data(), bad.size()));
  CHECK(!copy.deserialize(blob.data(), blob.size() - 1));
  CHECK(copy == node.profile);  // un fallo no pisa lo que había
}

TEST_CASE("perfil: deserialize rechaza cobertura imposible y tiempo prendido mayor a cobertura") {
  const WallTime wall = at_second(2 * D + 10 * H);
  Profile source({"pump"});
  source.record(wall, {true}, 900);
  const std::vector<uint8_t> valid = source.serialize();
  constexpr size_t kHeaderBytes = 9;
  constexpr size_t kIdsBytes = static_cast<size_t>(kProfileSlots) * 4;
  constexpr size_t kCoverageOffset = kHeaderBytes + kIdsBytes;
  constexpr size_t kValuesOffset = kCoverageOffset + static_cast<size_t>(kProfileSlots) * 2 + 4;
  const size_t index = static_cast<size_t>(absolute_slot(wall) % kProfileSlots);
  const size_t coverage = kCoverageOffset + index * 2;
  const size_t on = kValuesOffset + index * 2;
  const auto set_u16 = [](std::vector<uint8_t> &blob, size_t offset, uint16_t value) {
    blob[offset] = static_cast<uint8_t>(value & 0xFF);
    blob[offset + 1] = static_cast<uint8_t>(value >> 8);
  };
  const auto reject_without_change = [](const std::vector<uint8_t> &bad, std::vector<std::string> outputs) {
    Profile destination(outputs);
    const WallTime previous_wall = at_second(3 * D + 10 * H);
    destination.record(previous_wall, {false}, 900);
    const std::vector<uint8_t> before = destination.serialize();
    CHECK(!destination.deserialize(bad.data(), bad.size()));
    CHECK(destination.serialize() == before);
  };

  Profile boundary({"pump"});
  CHECK(boundary.deserialize(valid.data(), valid.size()));
  CHECK(boundary == source);  // covered=900 y on=900 son válidos en el límite

  std::vector<uint8_t> bad = valid;
  set_u16(bad, coverage, 901);
  reject_without_change(bad, {"pump"});

  bad = valid;
  set_u16(bad, coverage, 899);
  reject_without_change(bad, {"pump"});

  bad = valid;
  set_u16(bad, on, 901);
  reject_without_change(bad, {"pump"});
  reject_without_change(bad, {"removed"});  // también valida una salida que ya no existe
}

TEST_CASE("perfil: días desde 1970 para armar la hora del nodo") {
  CHECK_EQ(days_from_civil(1970, 1, 1), 0);
  CHECK_EQ(days_from_civil(2026, 9, 13), 20709);
  CHECK_EQ(days_from_civil(2024, 3, 1) - days_from_civil(2024, 2, 28), 2);  // bisiesto
}

TEST_CASE("guardado: una vez por franja de 15 min del día, con hora válida") {
  SaveTrigger trigger;
  CHECK(!trigger.due(cptest::no_time()));
  int saves = 0;
  for (int64_t s = 0; s < D; s++)
    saves += trigger.due(at_second(s)) ? 1 : 0;
  CHECK_EQ(saves, 96);  // una por cada franja del día, la primera incluida
}

TEST_CASE("guardado: sin hora no dispara y al volver sólo dispara si cambió la franja") {
  SaveTrigger trigger;
  CHECK(trigger.due(at_second(10 * H)));         // primera hora válida
  CHECK(!trigger.due(at_second(10 * H + 300)));  // misma franja
  int fired = 0;
  for (int64_t s = 0; s < H; s++)
    fired += trigger.due(cptest::no_time()) ? 1 : 0;
  CHECK_EQ(fired, 0);
  CHECK(!trigger.due(at_second(10 * H + 600)));  // vuelve en la misma franja: no hay cierre nuevo
  CHECK(trigger.due(at_second(10 * H + 900)));   // vuelve en la franja siguiente
}

namespace {

// Hora estimada (última guardada + uptime): valid y est en true, como el master.
WallTime estimada(WallTime w) {
  w.valid = true;
  w.est = true;
  return w;
}

// Dos días con una salida de cada tipo: luz prendida 10-12 h, riego 06:00-06:15, co2 siempre
// prendida y otra con 300 s al inicio de cada franja (duty 1/3).
Profile dos_dias_por_tipo() {
  Profile p({"luz1", "riego1", "co2", "otra1"});
  for (int64_t s = 0; s < 2 * D; s++) {
    const int64_t sod = s % D;
    const std::vector<bool> states{sod >= 10 * H && sod < 12 * H, sod >= 6 * H && sod < 6 * H + 900, true,
                                   (sod % 900) < 300};
    p.record(at_second(s), states, 1);
  }
  return p;
}

}  // namespace

TEST_CASE("tipo: luz, riego y co2 se leen como tales; cualquier otro texto es otra") {
  CHECK(tipo_desde_texto("luz") == Tipo::LUZ);
  CHECK(tipo_desde_texto("riego") == Tipo::RIEGO);
  CHECK(tipo_desde_texto("co2") == Tipo::CO2);
  CHECK(tipo_desde_texto("otra") == Tipo::OTRA);
  CHECK(tipo_desde_texto("algo") == Tipo::OTRA);
}

TEST_CASE("perfil: duty promedio de las últimas 48 h del perfil") {
  Profile solo_dia1({"deshumidificador"});
  for (int64_t s = 0; s < 3 * D; s++)
    solo_dia1.record(at_second(s), {s < D}, 1);
  CHECK_NEAR(solo_dia1.average_duty(0), 0.0, 1e-6);  // el día 1 queda fuera de la ventana
  Profile solo_dia2({"deshumidificador"});
  for (int64_t s = 0; s < 3 * D; s++)
    solo_dia2.record(at_second(s), {s >= D && s < 2 * D}, 1);
  CHECK_NEAR(solo_dia2.average_duty(0), 0.5, 1e-6);  // día 2 de 2 días de la ventana
  Profile vacio({"deshumidificador"});
  CHECK(vacio.average_duty(0) < 0.0f);
}

TEST_CASE("respaldo tipo: con hora válida la luz no prende por perfil, el resto lo sigue") {
  Profile p = dos_dias_por_tipo();
  NodeBackup b(&p);
  b.set_tipos({Tipo::LUZ, Tipo::RIEGO, Tipo::CO2, Tipo::OTRA});
  std::vector<bool> states{false, false, false, false};
  const int64_t inicio = 2 * D + 10 * H;
  b.heartbeat(0);
  int64_t on[4] = {0, 0, 0, 0};
  for (int64_t s = inicio - 200; s < inicio + 900; s++) {
    const uint32_t ms = static_cast<uint32_t>((s - (inicio - 200)) * 1000);
    for (const auto &c : b.tick(at_second(s), ms, states))
      states[c.output] = c.on;
    if (s >= inicio)
      for (size_t k = 0; k < 4; k++)
        on[k] += states[k] ? 1 : 0;
  }
  CHECK(b.mode() == NodeMode::BACKUP);
  CHECK_EQ(on[0], 0);    // luz: nunca se enciende por perfil
  CHECK_EQ(on[1], 0);    // riego: fuera de su franja
  CHECK_EQ(on[2], 900);  // co2: con hora válida sigue el perfil
  CHECK_EQ(on[3], 300);  // otra: su franja del perfil
}

TEST_CASE("respaldo tipo: con hora estimada luz apagada; riego sigue el perfil; co2 cerrada; otra repite duty") {
  Profile p = dos_dias_por_tipo();
  NodeBackup b(&p);
  b.set_tipos({Tipo::LUZ, Tipo::RIEGO, Tipo::CO2, Tipo::OTRA});
  std::vector<bool> states{false, false, false, false};
  const int64_t inicio = 2 * D + 10 * H;  // 10:00 del día 3, con hora estimada
  b.heartbeat(0);
  int64_t on[4] = {0, 0, 0, 0};
  for (int64_t s = inicio - 200; s < inicio + 900; s++) {
    const uint32_t ms = static_cast<uint32_t>((s - (inicio - 200)) * 1000);
    for (const auto &c : b.tick(estimada(at_second(s)), ms, states))
      states[c.output] = c.on;
    if (s >= inicio)
      for (size_t k = 0; k < 4; k++)
        on[k] += states[k] ? 1 : 0;
  }
  CHECK(b.mode() == NodeMode::BACKUP_NO_TIME);
  CHECK_EQ(on[0], 0);    // luz: la hora estimada no habilita ON
  CHECK_EQ(on[1], 0);    // riego: fuera de su franja
  CHECK_EQ(on[2], 0);    // co2: cerrada sin hora válida
  CHECK_EQ(on[3], 300);  // otra: repite su duty promedio (1/3 de la franja)
}

TEST_CASE("respaldo tipo: con hora estimada, riego y otra siguen después del tercer día") {
  Profile p = dos_dias_por_tipo();
  NodeBackup b(&p);  // recién reiniciado: nunca vio al master
  b.set_tipos({Tipo::LUZ, Tipo::RIEGO, Tipo::CO2, Tipo::OTRA});
  std::vector<bool> states{false, false, false, false};
  const int64_t inicio = 9 * D + 6 * H;
  int64_t on[4] = {0, 0, 0, 0};
  for (int64_t s = inicio - 200; s < inicio + 900; s++) {
    const uint32_t ms = static_cast<uint32_t>((s - (inicio - 200)) * 1000);
    for (const auto &c : b.tick(estimada(at_second(s)), ms, states))
      states[c.output] = c.on;
    if (s >= inicio)
      for (size_t k = 0; k < 4; k++)
        on[k] += states[k] ? 1 : 0;
  }
  CHECK(b.mode() == NodeMode::BACKUP_NO_TIME);
  CHECK_EQ(on[0], 0);
  CHECK_EQ(on[1], 900);  // riego: 06:00-06:15 del último día grabado
  CHECK_EQ(on[2], 0);
  CHECK_EQ(on[3], 300);
}

TEST_CASE("respaldo tipo: sin ninguna hora, luz y riego apagadas; co2 cerrada; otra repite su duty por uptime") {
  Profile p = dos_dias_por_tipo();
  NodeBackup b(&p);
  b.set_tipos({Tipo::LUZ, Tipo::RIEGO, Tipo::CO2, Tipo::OTRA});
  std::vector<bool> states{false, false, false, false};
  int64_t on[4] = {0, 0, 0, 0};
  b.heartbeat(0);
  for (uint32_t ms = 0; ms < 3780000; ms += 1000) {
    for (const auto &c : b.tick(cptest::no_time(), ms, states))
      states[c.output] = c.on;
    if (ms >= 180000)
      for (size_t k = 0; k < 4; k++)
        on[k] += states[k] ? 1 : 0;
  }
  CHECK(b.mode() == NodeMode::BACKUP_NO_TIME);
  CHECK_EQ(on[0], 0);
  CHECK_EQ(on[1], 0);
  CHECK_EQ(on[2], 0);
  CHECK_EQ(on[3], 1200);  // 300 s por cada franja de 900 s de uptime, en 3600 s
}

TEST_CASE("perfil: con hora estimada no graba, porque la hora no es confiable") {
  Profile p({"bomba"});
  NodeBackup b(&p);
  const std::vector<uint8_t> antes = p.serialize();
  const std::vector<bool> states{true};
  for (int64_t s = 0; s < 600; s++) {
    if (s % 30 == 0)
      b.heartbeat(static_cast<uint32_t>(s * 1000));
    b.tick(estimada(at_second(10 * H + s)), static_cast<uint32_t>(s * 1000), states);
  }
  CHECK(b.mode() == NodeMode::NORMAL);
  CHECK(p.serialize() == antes);
}

TEST_CASE("guardado: con hora estimada no dispara, ni al cambiar de franja") {
  SaveTrigger trigger;
  CHECK(!trigger.due(estimada(at_second(10 * H))));
  CHECK(!trigger.due(estimada(at_second(10 * H + 300))));
  CHECK(!trigger.due(estimada(at_second(10 * H + 900))));
}
