#include <string>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "node_light.h"
#include "profile.h"

using namespace cp;

namespace {
Latido real(int32_t seconds) { return Latido{true, 1790000000, false, seconds}; }
Latido parsed(const std::string &json) {
  Latido out;
  CHECK(parse_latido(json.data(), json.size(), out));
  return out;
}
void apply(NodeBackup &backup, uint32_t ms, std::vector<bool> &states, WallTime wall = {}) {
  for (const auto &cmd : backup.tick(wall, ms, states)) {
    CHECK(!cmd.on);  // Estas fixtures sólo contienen luces: nunca se emite un ON.
    states[cmd.output] = cmd.on;
  }
}
}  // namespace

TEST_CASE("potencia luz: latido valida plazo acotado y compatibilidad con campo ausente") {
  for (const auto &value : {"null", "0", "-1", "86401", "4294967296", "1.5", "true", "\"30\""}) {
    CHECK_EQ(parsed(std::string("{\"light_off_in_s\":") + value + "}").light_off_in_s, -1);
  }
  CHECK_EQ(parsed("{}").light_off_in_s, -1);
  CHECK_EQ(parsed("{\"light_off_in_s\":1}").light_off_in_s, 1);
  CHECK_EQ(parsed("{\"light_off_in_s\":86400}").light_off_in_s, 86400);
}

TEST_CASE("potencia luz: arranque sin latido real ignora plazo e intencion de ON") {
  NodeLight light(180000);
  CHECK(light.action(0) == NodeLightAction::OFF);
  CHECK(!light.keep_on(true, 1000));
  auto estimated = real(600);
  estimated.est = true;
  light.heartbeat(estimated, 2000);
  CHECK(light.action(2000) == NodeLightAction::OFF);
  estimated.est = false;
  estimated.epoch_s = 1;
  light.heartbeat(estimated, 3000);
  CHECK(light.action(3000) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: master viejo habilita orden explicita pero no respaldo sin plazo") {
  NodeLight light(180000);
  light.heartbeat(real(-1), 1000);
  CHECK(light.action(180999) == NodeLightAction::MASTER);
  CHECK(light.action(181000) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: sin master solo continua lo que ya estaba ON hasta el fin exacto") {
  NodeLight light(180000);
  light.heartbeat(real(600), 1000);
  CHECK(light.action(180999) == NodeLightAction::MASTER);
  CHECK(light.action(181000) == NodeLightAction::CONTINUE);
  CHECK(light.keep_on(true, 600999));
  CHECK(!light.keep_on(false, 600999));
  CHECK(light.action(601000) == NodeLightAction::OFF);
  CHECK(!light.keep_on(true, 601000));
  CHECK(light.action(1000000) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: plazo breve espera al silencio del master para cortar") {
  Profile p({"luces"});
  NodeBackup backup(&p);
  backup.set_tipos({Tipo::LUZ});
  backup.heartbeat(1000, real(10));
  std::vector<bool> states{true};
  apply(backup, 10999, states);
  CHECK(states[0]);
  apply(backup, 11000, states);
  CHECK(states[0]);
  CHECK(backup.mode() == NodeMode::NORMAL);
  apply(backup, 181000, states);
  CHECK(!states[0]);
}

TEST_CASE("potencia luz: plazo cuenta desde recepcion y se acorta con nuevo latido") {
  NodeLight light(180000);
  light.heartbeat(real(600), 1000);
  light.heartbeat(real(20), 31000);
  CHECK(light.action(50999) == NodeLightAction::MASTER);
  CHECK(light.action(51000) == NodeLightAction::MASTER);
  CHECK(light.action(211000) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: null o latido viejo revoca el plazo anterior") {
  for (const auto &json : {"{}", "{\"light_off_in_s\":null}", "{\"light_off_in_s\":999999}"}) {
    NodeLight light(180000);
    light.heartbeat(real(600), 0);
    light.heartbeat(parsed(json), 30000);
    CHECK(light.action(210000) == NodeLightAction::OFF);
  }
}

TEST_CASE("potencia luz: latido nocturno deja el OFF al master mientras siga vivo") {
  NodeLight light(180000);
  light.heartbeat(real(60), 1000);
  light.heartbeat(real(-1), 61000);  // llegó /cp/hb de noche pero se perdió la orden OFF
  CHECK(light.action(61000) == NodeLightAction::MASTER);
  CHECK(light.action(240999) == NodeLightAction::MASTER);
  CHECK(light.action(241000) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: multiples null no borran el corte pendiente y luego un latido permite orden nueva") {
  NodeLight light(180000);
  light.heartbeat(real(10), 1000);
  light.heartbeat(real(-1), 2000);
  light.heartbeat(real(-1), 3000);
  CHECK(light.action(10999) == NodeLightAction::MASTER);
  CHECK(light.action(11000) == NodeLightAction::MASTER);
  CHECK(light.action(190000) == NodeLightAction::OFF);
  light.heartbeat(real(-1), 191000);
  CHECK(light.action(191000) == NodeLightAction::MASTER);
}

TEST_CASE("potencia luz: salida fisica bloquea ON directo y queda cerrada tras llegar a cero") {
  NodeLightOutput output;
  CHECK_EQ(output.apply(NodeLightAction::CONTINUE, 0.8f), 0.0f);
  CHECK_EQ(output.apply(NodeLightAction::MASTER, 0.5f), 0.5f);
  CHECK_EQ(output.apply(NodeLightAction::CONTINUE, 0.4f), 0.4f);
  CHECK_EQ(output.apply(NodeLightAction::CONTINUE, 0.0f), 0.0f);
  CHECK_EQ(output.apply(NodeLightAction::CONTINUE, 0.9f), 0.0f);
  CHECK_EQ(output.apply(NodeLightAction::MASTER, 0.9f), 0.9f);
  CHECK_EQ(output.apply(NodeLightAction::OFF, 0.9f), 0.0f);
  CHECK_EQ(output.apply(NodeLightAction::CONTINUE, 0.9f), 0.0f);
}

TEST_CASE("potencia luz: master sin hora conserva un fin conocido solo tras hora real en este arranque") {
  NodeLight light(180000);
  light.heartbeat(real(600), 0);
  Latido no_time;
  no_time.light_off_in_s = 570;
  light.heartbeat(no_time, 30000);
  CHECK(light.action(210000) == NodeLightAction::CONTINUE);
  CHECK(light.action(600000) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: rollover de uptime y vencimiento no rearman el plazo") {
  NodeLight light(180000);
  const uint32_t start = UINT32_MAX - 200000U;
  light.heartbeat(real(600), start);
  CHECK(light.action(start + 180000U) == NodeLightAction::CONTINUE);
  CHECK(light.action(start + 599999U) == NodeLightAction::CONTINUE);
  CHECK(light.action(start + 600000U) == NodeLightAction::OFF);
  CHECK(light.action(start + 600000U + 0x80000000U) == NodeLightAction::OFF);
  CHECK(light.action(start + 600000U) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: latido adelantado no consume 49 dias ni restaura un plazo vencido") {
  NodeLight light(180000);
  light.heartbeat(real(1), 5001);
  CHECK(light.action(5000) == NodeLightAction::MASTER);
  CHECK(light.action(6000) == NodeLightAction::MASTER);
  CHECK(light.action(6001) == NodeLightAction::MASTER);
  CHECK(light.action(185001) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: millis atrasado no consume permiso ni mueve la base de uptime") {
  for (uint32_t lag : {1500U, 10000U, 3600000U, 0x7fffffffU}) {
    for (uint32_t start : {0U, UINT32_MAX - 50000U}) {
      NodeLight light(180000);
      light.heartbeat(real(600), start);
      CHECK(light.action(start + 100000U) == NodeLightAction::MASTER);  // Relay::loop
      CHECK(light.action(start + 100000U - lag) == NodeLightAction::MASTER);  // snapshot anterior
      CHECK(light.action(start + 179999U) == NodeLightAction::MASTER);
      CHECK(light.action(start + 180000U) == NodeLightAction::CONTINUE);
      CHECK(light.action(start + 599999U) == NodeLightAction::CONTINUE);
      CHECK(light.action(start + 600000U) == NodeLightAction::OFF);
    }
  }
}

TEST_CASE("potencia luz: master vivo conserva ON manual o atajo tras vencer la franja") {
  Profile p({"luces"});
  NodeBackup backup(&p);
  backup.set_tipos({Tipo::LUZ});
  backup.heartbeat(1000, real(10));
  std::vector<bool> states{true};
  CHECK(backup.tick(cptest::at(18, 0), 11000, states).empty());
  CHECK(backup.light_action(11000) == NodeLightAction::MASTER);
  // El master puede apagar por horario con su rampa, o mantener un manual/atajo.
  for (uint32_t ms = 31000; ms <= 301000; ms += 30000) {
    backup.heartbeat(ms, real(-1));
    CHECK(backup.tick(cptest::at(18, 0), ms, states).empty());
    CHECK(backup.light_action(ms) == NodeLightAction::MASTER);
  }
  apply(backup, 481000, states);  // sin master el plazo agotado sí corta
  CHECK(!states[0]);
}

TEST_CASE("potencia luz: cambiar a 24 horas o sensor no aplica el plazo viejo con master vivo") {
  for (const auto &mode : {"24h", "sensor"}) {
    (void) mode;  // Ambos modos transmiten null: no hay fin de franja conocido.
    NodeLight light(180000);
    light.heartbeat(real(10), 1000);
    light.heartbeat(real(-1), 6000);
    CHECK(light.action(11000) == NodeLightAction::MASTER);
    CHECK(light.keep_on(true, 11000));
    CHECK(light.keep_on(false, 11000));
    CHECK(light.action(186000) == NodeLightAction::OFF);
  }
}

TEST_CASE("potencia luz: reinicio pierde permiso aunque haya perfil ON y hora guardada o real") {
  Profile p({"luces"});
  for (int day = 0; day < 2; ++day) p.record(cptest::at(10, 0, 0, day), {true}, 900);
  for (int kind = 0; kind < 3; ++kind) {
    NodeBackup reboot(&p);
    reboot.set_tipos({Tipo::LUZ});
    std::vector<bool> states{true};  // incluso una intención restaurada indebidamente se corta
    auto wall = kind == 0 ? WallTime{} : cptest::at(10, 0, 0, 2);
    if (kind == 1) wall.est = true;
    apply(reboot, 1000, states, wall);
    CHECK(!states[0]);
    apply(reboot, 181000, states, wall);
    apply(reboot, 901000, states, wall);
    CHECK(!states[0]);
  }
}

TEST_CASE("potencia luz: respaldo no enciende salidas OFF ni vuelve a encender una apagada") {
  Profile p({"dim1", "dim2"});
  NodeBackup backup(&p);
  backup.set_tipos({Tipo::LUZ, Tipo::LUZ});
  backup.heartbeat(1000, real(600));
  std::vector<bool> states{true, false};
  apply(backup, 181000, states);
  CHECK(states[0]);
  CHECK(!states[1]);
  states[0] = false;
  apply(backup, 182000, states);
  CHECK(!states[0]);
  apply(backup, 601000, states);
  backup.heartbeat(602000, real(300));
  apply(backup, 602000, states);
  CHECK(!states[0]);  // recuperar master permite órdenes nuevas, no restaura intenciones
  CHECK(backup.light_action(602000) == NodeLightAction::MASTER);
}

namespace {
// Horario 06:00-18:00 visto a las 10:00 (franja vigente, faltan 8 h) o a las 19:00 (apagada, prende en 11 h).
Latido con_horario(int32_t on_in_s, int32_t on_s, int32_t off_in_s = -1) {
  Latido l = real(off_in_s);
  l.light_on_in_s = on_in_s;
  l.light_on_s = on_s;
  return l;
}
constexpr uint32_t kH = 3600000U;
}  // namespace

TEST_CASE("potencia luz: latido con horario se valida de a pares") {
  const auto p = parsed(R"({"light_on_in_s":72000,"light_on_s":43200})");
  CHECK_EQ(p.light_on_in_s, 72000);
  CHECK_EQ(p.light_on_s, 43200);
  for (const auto &json : {R"({"light_on_in_s":72000})", R"({"light_on_s":43200})",
                           R"({"light_on_in_s":86400,"light_on_s":43200})", R"({"light_on_in_s":-1,"light_on_s":43200})",
                           R"({"light_on_in_s":0,"light_on_s":0})", R"({"light_on_in_s":0,"light_on_s":86401})",
                           R"({"light_on_in_s":null,"light_on_s":43200})"}) {
    const auto bad = parsed(json);
    CHECK_EQ(bad.light_on_in_s, -1);
    CHECK_EQ(bad.light_on_s, -1);
  }
  const auto always = parsed(R"({"light_on_in_s":0,"light_on_s":86400})");
  CHECK_EQ(always.light_on_s, 86400);
}

TEST_CASE("potencia luz: horario contado termina la franja vigente y prende las siguientes") {
  NodeLight light(180000);
  // 10:00, prendida: faltan 8 h de luz y la próxima franja arranca en 20 h.
  light.heartbeat(con_horario(20 * 3600, 12 * 3600, 8 * 3600), 1000);
  CHECK(light.action(1000) == NodeLightAction::MASTER);
  // Muere el master: la franja vigente sólo conserva lo prendido (lo apagado no prende).
  CHECK(light.action(181000) == NodeLightAction::CONTINUE);
  CHECK(light.keep_on(true, 181000));
  CHECK(!light.keep_on(false, 181000));
  CHECK(light.action(1000 + 8 * kH - 1) == NodeLightAction::CONTINUE);
  // 18:00: apaga.
  CHECK(light.action(1000 + 8 * kH) == NodeLightAction::OFF);
  CHECK(light.action(1000 + 19 * kH) == NodeLightAction::OFF);
  // 06:00 del día siguiente: prende solo, también lo que estaba apagado.
  CHECK(light.action(1000 + 20 * kH - 1) == NodeLightAction::OFF);
  CHECK(light.action(1000 + 20 * kH) == NodeLightAction::ON);
  CHECK(light.keep_on(false, 1000 + 20 * kH));
  CHECK(light.action(1000 + 32 * kH - 1) == NodeLightAction::ON);
  CHECK(light.action(1000 + 32 * kH) == NodeLightAction::OFF);
  // Y así día tras día, mientras no se reinicie.
  CHECK(light.action(1000 + (20 + 24 * 5) * kH + 60000) == NodeLightAction::ON);
  CHECK(light.action(1000 + (32 + 24 * 5) * kH + 60000) == NodeLightAction::OFF);
  // Vuelve el master: manda él, y la cuenta arranca de su nuevo latido.
  light.heartbeat(con_horario(11 * 3600, 12 * 3600), 1000 + (32 + 24 * 5) * kH + 120000);
  CHECK(light.action(1000 + (32 + 24 * 5) * kH + 120000) == NodeLightAction::MASTER);
}

TEST_CASE("potencia luz: horario contado que arranca de noche prende en la próxima franja") {
  NodeLight light(180000);
  light.heartbeat(con_horario(11 * 3600, 12 * 3600), 1000);  // 19:00, apagada
  CHECK(light.action(181000) == NodeLightAction::OFF);
  CHECK(light.action(1000 + 11 * kH) == NodeLightAction::ON);
  CHECK(light.action(1000 + 23 * kH) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: siempre prendidas sin master conserva y nunca apaga ni prende") {
  NodeLight light(180000);
  light.heartbeat(con_horario(0, 86400), 1000);
  CHECK(light.action(181000) == NodeLightAction::CONTINUE);
  CHECK(light.action(1000 + 30 * 24 * kH / 10) == NodeLightAction::CONTINUE);
}

TEST_CASE("potencia luz: latido sin horario lo revoca y el reinicio pierde la cuenta") {
  NodeLight light(180000);
  light.heartbeat(con_horario(11 * 3600, 12 * 3600), 1000);
  light.heartbeat(real(-1), 2000);  // mantenimiento o master viejo: sin horario
  CHECK(light.action(1000 + 11 * kH) == NodeLightAction::OFF);
  NodeLight rebooted(180000);  // un reinicio: sin latido real, nada prende
  CHECK(rebooted.action(1000 + 11 * kH) == NodeLightAction::OFF);
}

TEST_CASE("potencia luz: horario contado cruza el wrap de millis") {
  NodeLight light(180000);
  const uint32_t t0 = 0xFFFFFFFFU - 2 * kH;
  light.heartbeat(con_horario(11 * 3600, 12 * 3600), t0);
  CHECK(light.action(t0 + 5 * kH) == NodeLightAction::OFF);
  CHECK(light.action(t0 + 11 * kH) == NodeLightAction::ON);
  CHECK(light.action(t0 + 23 * kH) == NodeLightAction::OFF);
}
