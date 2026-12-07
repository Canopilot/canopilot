#include <cstdio>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "profile.h"

using namespace cp;
using cptest::at_second;

// Evidencia de T22 (millis de 32 bits): cp_node.cpp loop() toma now = millis() y DESPUES lee el contador
// de latidos; handleRequest() toma heartbeat_ms_ = millis() y DESPUES incrementa el contador. Un latido que
// entra entre esas dos lecturas llega con un ms mas que `now`; ms_since(latido, now) da ~49,7 dias de
// silencio y el nodo entra en respaldo sin que se haya callado nadie.

TEST_CASE("latido: latido con millis adelantado en 1 ms no manda al nodo a respaldo") {
  Profile p({"rele1"});
  NodeBackup b(&p);
  std::vector<bool> states{false};
  b.heartbeat(5001);  // latido tomado un ms despues de `now`
  auto cmds = b.tick(at_second(12 * 3600), 5000, states);
  std::printf("      modo=%s comandos=%d\n", to_string(b.mode()), static_cast<int>(cmds.size()));
  CHECK(b.mode() == NodeMode::NORMAL);
  CHECK(cmds.empty());
}

TEST_CASE("latido: latido en el mismo ms que now queda en NORMAL") {
  Profile p({"rele1"});
  NodeBackup b(&p);
  std::vector<bool> states{false};
  b.heartbeat(5000);
  auto cmds = b.tick(at_second(12 * 3600), 5000, states);
  CHECK(b.mode() == NodeMode::NORMAL);
  CHECK(cmds.empty());
}

TEST_CASE("latido: silencio real de 30 dias sigue mandando a respaldo") {
  // La ventana de adelanto (1 s) no debe tragarse un silencio largo: 30 dias > 24,8 dias (mitad del rango).
  Profile p({"rele1"});
  NodeBackup b(&p);
  std::vector<bool> states{false};
  b.heartbeat(0);
  b.tick(at_second(12 * 3600), 30u * 86400000u, states);
  CHECK(b.mode() == NodeMode::BACKUP);
}

// Al salir de BACKUP, la gracia de 60 s cuenta desde el latido. Si el latido va 1 ms
// adelante del tick, ms_since(grace_since, now) da ~49,7 dias y la gracia termina en el primer tick.
TEST_CASE("salir de respaldo con latido adelantado respeta los 60 s de gracia") {
  Profile p({"rele1"});
  NodeBackup b(&p);
  std::vector<bool> states{true};
  const WallTime w = at_second(12 * 3600);
  b.heartbeat(0);
  b.tick(w, 200000, states);
  CHECK(b.mode() == NodeMode::BACKUP);
  b.heartbeat(200001);  // vuelve el master con el latido 1 ms por delante del tick
  CHECK(b.mode() == NodeMode::NORMAL);
  const std::vector<uint8_t> antes = p.serialize();
  for (uint32_t ms = 200000; ms < 260000; ms += 1000)
    b.tick(w, ms, states);
  CHECK(p.serialize() == antes);  // dentro de la gracia no graba
  b.tick(w, 260001, states);      // pasados los 60 s desde el latido, sí graba
  CHECK(p.serialize() != antes);
}

TEST_CASE("control: salir de respaldo con latido en el mismo ms respeta los 60 s de gracia") {
  Profile p({"rele1"});
  NodeBackup b(&p);
  std::vector<bool> states{true};
  const WallTime w = at_second(12 * 3600);
  b.heartbeat(0);
  b.tick(w, 200000, states);
  CHECK(b.mode() == NodeMode::BACKUP);
  b.heartbeat(200000);
  CHECK(b.mode() == NodeMode::NORMAL);
  const std::vector<uint8_t> antes = p.serialize();
  for (uint32_t ms = 200000; ms < 260000; ms += 1000)
    b.tick(w, ms, states);
  CHECK(p.serialize() == antes);
  b.tick(w, 260000, states);
  CHECK(p.serialize() != antes);
}
