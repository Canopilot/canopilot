// Programa de riego: riegos dentro de la luz, ms por unidad, due_shot y el JSON de la API.
#include "harness.h"
#include "irrigation_program.h"
#include <ArduinoJson.h>

#include <cmath>
#include <string>
#include <vector>

using namespace cp;

namespace {

ZoneProgram seconds_zone(std::vector<ProgramBlock> blocks) {
  ZoneProgram p;
  p.enabled = true;
  p.unit = ShotUnit::SECONDS;
  p.blocks = blocks;
  return p;
}

ZoneProgram ml_zone(float flow, std::vector<ProgramBlock> blocks) {
  ZoneProgram p = seconds_zone(blocks);
  p.unit = ShotUnit::ML;
  p.flow_ml_min = flow;
  return p;
}

std::string str_shots(const std::vector<Shot> &v) {
  std::string s;
  for (const auto &x : v) {
    if (!s.empty()) s += ",";
    s += std::to_string(x.minute) + ":" + std::to_string(x.ms);
  }
  return s;
}

std::string str_mins(const std::vector<uint32_t> &v) {
  std::string s;
  for (uint32_t m : v) {
    if (!s.empty()) s += ",";
    s += std::to_string(m);
  }
  return s;
}

bool same_zone(const ZoneProgram &a, const ZoneProgram &b) {
  if (a.enabled != b.enabled || a.unit != b.unit || a.flow_ml_min != b.flow_ml_min) return false;
  if (a.blocks.size() != b.blocks.size()) return false;
  for (size_t i = 0; i < a.blocks.size(); i++) {
    const ProgramBlock &x = a.blocks[i];
    const ProgramBlock &y = b.blocks[i];
    if (x.count != y.count || x.amount != y.amount || x.start_min != y.start_min || x.every_min != y.every_min)
      return false;
  }
  return true;
}

// JSON con una zona: `head` son sus campos sueltos y `blocks` el contenido del arreglo de bloques.
std::string one_zone(const std::string &blocks,
                     const std::string &head = "\"zone\":1,\"enabled\":true,\"unit\":\"s\"") {
  return "{\"zones\":[{" + head + ",\"blocks\":[" + blocks + "]}]}";
}

const std::string kBlockOk = "{\"count\":4,\"amount\":120,\"start_min\":120,\"every_min\":120}";

// Debe rechazar el JSON y dejar intacto lo que ya estaba cargado (zona 1 habilitada, prime 7).
bool rejects(const std::string &json) {
  std::vector<ZoneProgram> out(kProgramZones);
  out[0].enabled = true;
  std::vector<uint32_t> prime(kProgramZones, 7);
  const std::string err = read_programs(json, out, prime);
  return !err.empty() && out[0].enabled && prime[0] == 7;
}

}  // namespace

TEST_CASE("riego programa: los riegos caen en la luz y su ms sale de segundos") {
  // Luz 06:00 a 18:00. Cuatro riegos de 120 s: el primero a las 2 h de prender, después cada 2 h.
  const ZoneProgram p = seconds_zone({ProgramBlock{4, 120.0f, 120, 120}});
  CHECK_EQ(str_shots(shots_of_day(p, 360, 720)), std::string("480:120000,600:120000,720:120000,840:120000"));
  CHECK_EQ(str_mins(shots_outside_light(p, 360, 720)), std::string(""));
}

TEST_CASE("riego programa: la luz que cruza medianoche cuenta el 00:00 y el 02:00 queda afuera") {
  // Luz 20:00 a 02:00 (360 min). Riegos a 4, 6 y 8 h del prendido: 00:00 adentro; 02:00 (fin, excluido) y 04:00 afuera.
  const ZoneProgram p = seconds_zone({ProgramBlock{3, 60.0f, 240, 120}});
  CHECK_EQ(str_shots(shots_of_day(p, 1200, 360)), std::string("0:60000"));
  CHECK_EQ(str_mins(shots_outside_light(p, 1200, 360)), std::string("120,240"));
}

TEST_CASE("riego programa: un bloque que se pasa del fin de la luz deja afuera los de después") {
  // Luz 06:00 a 07:00. Riegos a 30, 60, 90 y 120 min del prendido: sólo el de 06:30 entra (60 es el fin).
  const ZoneProgram p = seconds_zone({ProgramBlock{4, 10.0f, 30, 30}});
  CHECK_EQ(str_shots(shots_of_day(p, 360, 60)), std::string("390:10000"));
  CHECK_EQ(str_mins(shots_outside_light(p, 360, 60)), std::string("420,450,480"));
}

TEST_CASE("riego programa: dentro de la luz se decide por minuto del día, no por el índice r del bloque") {
  // Luz 23:00 a 01:00 (120 min). Riegos desde las 00:10 cada 500 min: el 2º cae a 07:30 y el 3º a 15:50 (afuera);
  // el 4º vuelve a las 00:10 del día siguiente, dentro de la luz, aunque su r (1510) sea mayor que los 120 min.
  const ZoneProgram p = seconds_zone({ProgramBlock{4, 10.0f, 10, 500}});
  CHECK_EQ(str_shots(shots_of_day(p, 1380, 120)), std::string("10:10000,1390:10000"));
  CHECK_EQ(str_mins(shots_outside_light(p, 1380, 120)), std::string("450,950"));
}

TEST_CASE("riego programa: dos bloques en el mismo minuto gana el primero") {
  const ZoneProgram a = seconds_zone({ProgramBlock{1, 100.0f, 60, 60}, ProgramBlock{1, 50.0f, 60, 60}});
  CHECK_EQ(str_shots(shots_of_day(a, 0, 600)), std::string("60:100000"));
  const ZoneProgram b = seconds_zone({ProgramBlock{1, 50.0f, 60, 60}, ProgramBlock{1, 100.0f, 60, 60}});
  CHECK_EQ(str_shots(shots_of_day(b, 0, 600)), std::string("60:50000"));
}

TEST_CASE("riego programa: los riegos salen ordenados por minuto aunque los bloques no") {
  const ZoneProgram p = seconds_zone({ProgramBlock{1, 10.0f, 300, 60}, ProgramBlock{1, 20.0f, 60, 60}});
  CHECK_EQ(str_shots(shots_of_day(p, 0, 600)), std::string("60:20000,300:10000"));
}

TEST_CASE("riego programa: apagado no riega y sin luz todos quedan afuera") {
  ZoneProgram off = seconds_zone({ProgramBlock{2, 60.0f, 120, 120}});
  off.enabled = false;
  CHECK_EQ(str_shots(shots_of_day(off, 360, 720)), std::string(""));
  CHECK_EQ(str_mins(shots_outside_light(off, 360, 720)), std::string(""));
  const ZoneProgram on = seconds_zone({ProgramBlock{2, 60.0f, 120, 120}});
  CHECK_EQ(str_shots(shots_of_day(on, 360, 0)), std::string(""));
  CHECK_EQ(str_mins(shots_outside_light(on, 360, 0)), std::string("480,600"));
}

TEST_CASE("riego programa: ML sin caudal no corre y su ms es 0") {
  const ZoneProgram p = ml_zone(0.0f, {ProgramBlock{2, 10.0f, 120, 120}});
  CHECK_EQ(str_shots(shots_of_day(p, 360, 720)), std::string(""));
  CHECK_EQ(str_mins(shots_outside_light(p, 360, 720)), std::string(""));
  CHECK_EQ(shot_ms(p, 10.0f), 0u);
}

TEST_CASE("riego programa: ML con caudal da ms = ml / (ml/min) * 60000") {
  const ZoneProgram p = ml_zone(2.0f, {ProgramBlock{1, 10.0f, 60, 60}});
  CHECK_EQ(shot_ms(p, 10.0f), 300000u);
  CHECK_EQ(str_shots(shots_of_day(p, 0, 600)), std::string("60:300000"));
}

TEST_CASE("riego programa: shot_ms por unidad, y 0 cuando no se puede") {
  ZoneProgram s;
  CHECK_EQ(shot_ms(s, 2.5f), 2500u);
  CHECK_EQ(shot_ms(s, 0.0f), 0u);
  CHECK_EQ(shot_ms(s, -3.0f), 0u);
  CHECK_EQ(shot_ms(s, std::nanf("")), 0u);
  CHECK_EQ(shot_ms(s, 1e9f), UINT32_MAX);  // 1e12 ms no entra en uint32: satura
  const ZoneProgram m = ml_zone(4.0f, {});
  CHECK_EQ(shot_ms(m, 1.5f), 22500u);
}

TEST_CASE("riego programa: due_shot cubre 120 s desde el minuto y no más") {
  const std::vector<Shot> shots = {Shot{600, 1000}};
  CHECK_EQ(due_shot(shots, 36000), 0);
  CHECK_EQ(due_shot(shots, 36119), 0);
  CHECK_EQ(due_shot(shots, 36120), -1);
  CHECK_EQ(due_shot(shots, 35999), -1);
  CHECK_EQ(due_shot({}, 36000), -1);
}

TEST_CASE("riego programa: due_shot cruza medianoche: el 23:59 cubre los primeros 60 s del día") {
  const std::vector<Shot> shots = {Shot{1439, 1000}};
  CHECK_EQ(due_shot(shots, 86339), -1);
  CHECK_EQ(due_shot(shots, 86340), 0);
  CHECK_EQ(due_shot(shots, 30), 0);
  CHECK_EQ(due_shot(shots, 59), 0);
  CHECK_EQ(due_shot(shots, 60), -1);
}

TEST_CASE("riego programa: si dos riegos caen en la misma ventana devuelve el más temprano") {
  const std::vector<Shot> shots = {Shot{600, 1000}, Shot{601, 1000}};
  CHECK_EQ(due_shot(shots, 36060), 0);
  CHECK_EQ(due_shot(shots, 36150), 1);
}

TEST_CASE("riego programa: con cruce de medianoche gana el que venció antes, aunque tenga índice mayor") {
  // Riego a las 00:00 (índice 0) y a las 23:59 (índice 1). A las 00:00:30 el de 23:59 lleva 90 s y el de 00:00 lleva 30 s.
  const std::vector<Shot> shots = {Shot{0, 1000}, Shot{1439, 1000}};
  CHECK_EQ(due_shot(shots, 30), 1);
  CHECK_EQ(due_shot(shots, 100), 0);
}

TEST_CASE("riego programa: program_slot tiene la forma prog:z<zona>:<minuto>") {
  CHECK_EQ(program_slot(2, 600), std::string("prog:z2:600"));
}

TEST_CASE("riego programa: read_programs lee zonas 1-based, prime y deja apagadas las que faltan") {
  const std::string json =
      "{\"zones\":["
      "{\"zone\":1,\"enabled\":true,\"unit\":\"s\",\"flow_ml_min\":0,\"prime_s\":5,"
      "\"blocks\":[{\"count\":4,\"amount\":120,\"start_min\":120,\"every_min\":120}]},"
      "{\"zone\":2,\"enabled\":true,\"unit\":\"ml\",\"flow_ml_min\":2.5,\"prime_s\":0,"
      "\"blocks\":[{\"count\":2,\"amount\":10,\"start_min\":60,\"every_min\":30},"
      "{\"count\":1,\"amount\":5,\"start_min\":600,\"every_min\":1}]}]}";
  std::vector<ZoneProgram> out;
  std::vector<uint32_t> prime;
  CHECK_EQ(read_programs(json, out, prime), std::string(""));
  CHECK_EQ(out.size(), static_cast<size_t>(kProgramZones));
  CHECK_EQ(prime.size(), static_cast<size_t>(kProgramZones));
  // Si el tamaño no es el correcto, el CHECK de arriba ya lo reportó: no indexar lo que no existe.
  if (out.size() != static_cast<size_t>(kProgramZones) || prime.size() != static_cast<size_t>(kProgramZones)) return;
  CHECK(out[0].enabled && out[0].unit == ShotUnit::SECONDS);
  CHECK_EQ(out[0].blocks.size(), static_cast<size_t>(1));
  if (!out[0].blocks.empty()) CHECK_EQ(out[0].blocks[0].count, 4);
  CHECK_EQ(prime[0], 5u);
  CHECK(out[1].enabled && out[1].unit == ShotUnit::ML);
  CHECK_EQ(out[1].flow_ml_min, 2.5f);
  CHECK_EQ(out[1].blocks.size(), static_cast<size_t>(2));
  if (out[1].blocks.size() >= 2) CHECK_EQ(out[1].blocks[1].start_min, 600);
  CHECK_EQ(prime[1], 0u);
  CHECK(!out[2].enabled && !out[3].enabled);
  CHECK_EQ(prime[2] + prime[3], 0u);
}

TEST_CASE("riego programa: read_programs sin prime_s en la zona conserva el cebado que tenía") {
  const std::string json =
      "{\"zones\":["
      "{\"zone\":1,\"enabled\":true,\"unit\":\"s\",\"prime_s\":9,"
      "\"blocks\":[{\"count\":1,\"amount\":5,\"start_min\":60,\"every_min\":60}]},"
      "{\"zone\":2,\"enabled\":true,\"unit\":\"s\","
      "\"blocks\":[{\"count\":1,\"amount\":5,\"start_min\":60,\"every_min\":60}]}]}";
  std::vector<ZoneProgram> out;
  std::vector<uint32_t> prime = {1, 7, 3, 0, 0, 0, 0, 0};
  CHECK_EQ(read_programs(json, out, prime), std::string(""));
  CHECK_EQ(prime[0], 9u);  // viene en el JSON: se toma
  CHECK_EQ(prime[1], 7u);  // la zona 2 no lo manda: se conserva
  CHECK_EQ(prime[2], 3u);  // la zona 3 no viene en el arreglo: también se conserva
}

TEST_CASE("riego programa: read_programs acepta la zona 8 y la 9 se rechaza") {
  std::vector<ZoneProgram> out;
  std::vector<uint32_t> prime;
  CHECK_EQ(read_programs(one_zone(kBlockOk, "\"zone\":8,\"enabled\":true,\"unit\":\"s\""), out, prime), std::string(""));
  CHECK_EQ(out.size(), 8U);
  if (out.size() != 8U) return;
  CHECK(out[7].enabled);
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":9,\"enabled\":true,\"unit\":\"s\"")));
}

TEST_CASE("riego programa: ML sin caudal apagado se acepta, se guarda antes de calibrar") {
  std::vector<ZoneProgram> out;
  std::vector<uint32_t> prime;
  CHECK_EQ(read_programs(one_zone(kBlockOk, "\"zone\":1,\"enabled\":false,\"unit\":\"ml\",\"flow_ml_min\":0"), out,
                         prime),
           std::string(""));
}

TEST_CASE("riego programa: read_programs rechaza JSON inválido o fuera de rango y no toca lo cargado") {
  CHECK(rejects("{"));
  CHECK(rejects("[]"));
  CHECK(rejects("{}"));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":0,\"enabled\":true,\"unit\":\"s\"")));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":9,\"enabled\":true,\"unit\":\"s\"")));
  CHECK(rejects("{\"zones\":[{\"zone\":1,\"enabled\":true,\"unit\":\"s\",\"blocks\":[" + kBlockOk +
                "]},{\"zone\":1,\"enabled\":false,\"unit\":\"s\",\"blocks\":[" + kBlockOk + "]}]}"));
  CHECK(rejects(one_zone("{\"count\":0,\"amount\":120,\"start_min\":120,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":49,\"amount\":120,\"start_min\":120,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":2.5,\"amount\":120,\"start_min\":120,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":4,\"amount\":0,\"start_min\":120,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":4,\"amount\":-1,\"start_min\":120,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":4,\"amount\":120,\"start_min\":1440,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":4,\"amount\":120,\"start_min\":-1,\"every_min\":120}")));
  CHECK(rejects(one_zone("{\"count\":4,\"amount\":120,\"start_min\":120,\"every_min\":0}")));
  CHECK(rejects(one_zone("{\"count\":4,\"amount\":120,\"start_min\":120,\"every_min\":1441}")));
  CHECK(rejects(one_zone("")));
  std::string nine;
  for (int i = 0; i < 9; i++) nine += (i ? "," : "") + kBlockOk;
  CHECK(rejects(one_zone(nine)));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":1,\"enabled\":true,\"unit\":\"ml\",\"flow_ml_min\":100001")));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":1,\"enabled\":true,\"unit\":\"ml\",\"flow_ml_min\":-1")));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":1,\"enabled\":true,\"unit\":\"ml\",\"flow_ml_min\":0")));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":1,\"enabled\":true,\"unit\":\"x\"")));
  CHECK(rejects(one_zone(kBlockOk, "\"zone\":1,\"enabled\":true,\"unit\":\"s\",\"prime_s\":-1")));
}

TEST_CASE("riego programa: write_programs y read_programs se devuelven lo mismo") {
  std::vector<ZoneProgram> in(kProgramZones);
  in[0] = seconds_zone({ProgramBlock{4, 120.0f, 120, 120}});
  in[1] = ml_zone(2.5f, {ProgramBlock{2, 10.5f, 60, 30}, ProgramBlock{1, 5.0f, 600, 1}});
  in[1].enabled = false;
  const std::vector<uint32_t> prime_in = {5, 0, 12, 0, 0, 0, 0, 0};  // una entrada por zona (kProgramZones)
  const std::string json = write_programs(in, prime_in);
  std::vector<ZoneProgram> out;
  std::vector<uint32_t> prime_out;
  CHECK_EQ(read_programs(json, out, prime_out), std::string(""));
  CHECK_EQ(out.size(), in.size());
  for (size_t i = 0; i < in.size() && i < out.size(); i++) CHECK(same_zone(in[i], out[i]));
  CHECK(prime_out == prime_in);
}

// UX parte 3: el master publica si la zona se programó alguna vez (programmed), para que la web no confunda una zona
// guardada apagada con el bloque de fábrica con una que nunca se programó.
TEST_CASE("riego programa: programmed distingue guardada de fábrica apagada de nunca programada") {
  std::vector<ZoneProgram> out;
  std::vector<uint32_t> prime;
  const std::string fabrica = R"("enabled":false,"unit":"s","blocks":[{"count":4,"amount":120,"start_min":120,"every_min":120}])";
  CHECK_EQ(read_programs(std::string(R"({"zones":[{"zone":1,)") + fabrica + R"(,"programmed":true},{"zone":2,)" + fabrica +
                             R"(},{"zone":3,"enabled":false,"unit":"s","blocks":[{"count":3,"amount":90,"start_min":0,"every_min":60}]}]})",
                         out, prime),
           std::string(""));
  CHECK(out[0].programmed);   // guardada así a propósito
  CHECK(!out[1].programmed);  // sin el campo y con el bloque de fábrica apagado: nunca programada
  CHECK(out[2].programmed);   // sin el campo, con bloques propios
  CHECK(!out[3].programmed);  // ausente del JSON
  JsonDocument doc;
  CHECK(!deserializeJson(doc, write_programs(out, prime)));
  CHECK(doc["zones"][0]["programmed"].as<bool>());
  CHECK(!doc["zones"][1]["programmed"].as<bool>());
  CHECK(doc["zones"][1]["programmed"].is<bool>());
  CHECK(!doc["zones"][7]["programmed"].as<bool>());
  CHECK(read_programs(R"({"zones":[{"zone":1,"enabled":false,"unit":"s","programmed":"si","blocks":[{"count":1,"amount":5,"start_min":0,"every_min":60}]}]})", out, prime) != "");
}
