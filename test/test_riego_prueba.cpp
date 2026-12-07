#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

// Modo prueba de riego (CONTRATO.md): sólo API HTTP y /state, para que el test compile contra el código actual
// y falle por aserción mientras la prueba no exista.
namespace {

JsonDocument json(const ApiResponse &response) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  return doc;
}

ApiResponse post(Master &m, const std::string &path, const std::string &body, uint32_t ms = 0,
                 const WallTime &wall = cptest::at(10, 0)) {
  return m.api("POST", "/cp/api/" + path, "", body, wall, ms);
}

JsonDocument state(Master &m, uint32_t ms = 0, const WallTime &wall = cptest::at(10, 0)) {
  return json(m.api("GET", "/cp/api/state", "", "", wall, ms));
}

// Riego confirmado: bomba riego1/bomba y válvula de la zona 1 riego1/zona1 (el mismo fixture de riego).
void start_riego(Master &m) {
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
                   {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
                   {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
                   {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})",
                 at(10, 0), 0)
               .status,
           200);
  m.take_outbox();
}

// Sólo los COMMAND (los sondeos de estado no cuentan).
std::vector<HttpRequest> commands(Master &m) {
  std::vector<HttpRequest> out;
  for (const auto &request : m.take_outbox())
    if (request.purpose == HttpRequest::Purpose::COMMAND) out.push_back(request);
  return out;
}

bool sent(const std::vector<HttpRequest> &cmds, const std::string &output, const std::string &verb) {
  for (const auto &command : cmds)
    if (command.output == output && command.path.find(verb) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST_CASE("riego prueba: zona abre sólo su válvula, sin bomba, y la cierra a los N s") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigation/test", R"({"zone":1,"seconds":5})", 1000).status, 200);
  m.tick(at(10, 0), 1000);
  auto cmds = commands(m);
  CHECK(sent(cmds, "riego1/zona1", "turn_on"));
  CHECK(!sent(cmds, "riego1/bomba", "turn_on"));
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 1000);
  m.tick(at(10, 0), 5999);
  CHECK(!sent(commands(m), "riego1/zona1", "turn_off"));
  m.tick(at(10, 0), 6000);
  cmds = commands(m);
  CHECK(sent(cmds, "riego1/zona1", "turn_off"));
  CHECK(!sent(cmds, "riego1/bomba", "turn_on"));
}

TEST_CASE("riego prueba: bomba sin válvula prende N s y se apaga; el bloqueo bomba-sin-válvula no la frena") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigation/test", R"({"pump":true,"seconds":3})", 1000).status, 200);
  m.tick(at(10, 0), 1000);
  auto cmds = commands(m);
  CHECK(sent(cmds, "riego1/bomba", "turn_on"));
  CHECK(!sent(cmds, "riego1/zona1", "turn_on"));
  m.room().on_device_state("riego1/bomba", true, at(10, 0), 1000);
  m.tick(at(10, 0), 3999);
  CHECK(!sent(commands(m), "riego1/bomba", "turn_off"));
  m.tick(at(10, 0), 4000);
  CHECK(sent(commands(m), "riego1/bomba", "turn_off"));
}

TEST_CASE("riego prueba: segundos fuera de rango y zona inexistente responden 400") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  auto r = post(m, "irrigation/test", R"({"pump":true,"seconds":11})", 1000);
  CHECK_EQ(r.status, 400);
  CHECK(json(r)["error"] == "segundos fuera de rango");
  r = post(m, "irrigation/test", R"({"zone":1,"seconds":301})", 1000);
  CHECK_EQ(r.status, 400);
  CHECK(json(r)["error"] == "segundos fuera de rango");
  r = post(m, "irrigation/test", R"({"zone":9,"seconds":5})", 1000);
  CHECK_EQ(r.status, 400);
  CHECK(json(r)["error"] == "zona inexistente");
  CHECK(state(m, 1000)["irrigation"]["test"].isNull());
}

TEST_CASE("riego prueba: con un riego en curso responde 409 ya hay un riego en curso") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigate", R"({"zone":1,"seconds":300})", 0).status, 200);
  m.tick(at(10, 0), 0);
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 1000);
  m.tick(at(10, 0), 1000);
  auto r = post(m, "irrigation/test", R"({"zone":1,"seconds":5})", 1000);
  CHECK_EQ(r.status, 409);
  CHECK(json(r)["error"] == "ya hay un riego en curso");
  r = post(m, "irrigation/test", R"({"pump":true,"seconds":3})", 1000);
  CHECK_EQ(r.status, 409);
  CHECK(json(r)["error"] == "ya hay un riego en curso");
}

TEST_CASE("riego prueba: con presostato, la prueba de bomba responde 409 con presostato la bomba queda prendida") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigation/pump", R"({"pressure_switch":true})", 0).status, 200);
  auto r = post(m, "irrigation/test", R"({"pump":true,"seconds":3})", 1000);
  CHECK_EQ(r.status, 409);
  CHECK(json(r)["error"] == "con presostato la bomba queda prendida");
  // La prueba de zona sigue disponible con presostato: abre sólo la válvula.
  CHECK_EQ(post(m, "irrigation/test", R"({"zone":1,"seconds":5})", 1000).status, 200);
}

TEST_CASE("riego prueba: stop corta la prueba en curso y sin prueba también responde ok") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigation/test/stop", "{}", 0).status, 200);
  CHECK_EQ(post(m, "irrigation/test", R"({"zone":1,"seconds":60})", 1000).status, 200);
  m.tick(at(10, 0), 1000);
  commands(m);
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 1000);
  CHECK_EQ(post(m, "irrigation/test/stop", "{}", 3000).status, 200);
  m.tick(at(10, 0), 3000);
  CHECK(sent(commands(m), "riego1/zona1", "turn_off"));
  CHECK(state(m, 3000)["irrigation"]["test"].isNull());
}

TEST_CASE("riego prueba: parar el riego también corta la prueba en curso") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigation/test", R"({"zone":1,"seconds":60})", 1000).status, 200);
  m.tick(at(10, 0), 1000);
  commands(m);
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 1000);
  CHECK_EQ(post(m, "irrigate/stop", "{}", 3000).status, 200);
  m.tick(at(10, 0), 3000);
  CHECK(sent(commands(m), "riego1/zona1", "turn_off"));
  CHECK(state(m, 3000)["irrigation"]["test"].isNull());
}

TEST_CASE("riego prueba: /cp/api/irrigate con una prueba en curso responde 409 hay una prueba en curso") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK_EQ(post(m, "irrigation/test", R"({"zone":1,"seconds":60})", 1000).status, 200);
  const auto r = post(m, "irrigate", R"({"zone":2,"seconds":300})", 1000);
  CHECK_EQ(r.status, 409);
  CHECK(json(r)["error"] == "hay una prueba en curso");
}

TEST_CASE("riego prueba: /state trae irrigation.test con kind, zone y remaining_s; null al vencer") {
  Master m(nullptr, nullptr, nullptr);
  start_riego(m);
  CHECK(state(m, 1000)["irrigation"]["test"].isNull());
  CHECK_EQ(post(m, "irrigation/test", R"({"zone":1,"seconds":30})", 1000).status, 200);
  const auto zone_state = state(m, 11000);
  CHECK(zone_state["irrigation"]["test"]["kind"] == "zone");
  CHECK(zone_state["irrigation"]["test"]["zone"] == 1);
  const int zone_remaining = zone_state["irrigation"]["test"]["remaining_s"] | -1;
  CHECK(zone_remaining >= 19 && zone_remaining <= 20);
  m.tick(at(10, 0), 31000);
  CHECK(state(m, 31000)["irrigation"]["test"].isNull());
  CHECK_EQ(post(m, "irrigation/test", R"({"pump":true,"seconds":3})", 40000).status, 200);
  const auto pump_state = state(m, 40000);
  CHECK(pump_state["irrigation"]["test"]["kind"] == "pump");
  CHECK(pump_state["irrigation"]["test"]["zone"] == 0);
}
