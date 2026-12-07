// Regresiones de integración: interacciones entre funciones que, por separado, no se ven.
#include <string>
#include <vector>

#include "harness.h"
#include "irrigation.h"
#include "master.h"
#include "room_sim.h"

using namespace cp;
using cptest::at;

TEST_CASE("integración: un riego manual que reemplaza un turno horario en cola no hereda su marca") {
  // dueno-riego-marca (marca por turno horario) + m4i-irrigation-manual (el pedido manual reemplaza en cola).
  Irrigation irrigation(cptest::irrigation_room().irrigation);
  Arbiter arbiter;
  CHECK(irrigation.request(1, 60000, Owner::RULE, "regla:turno", "turno", 100));
  CHECK(irrigation.request(1, 60000, Owner::MANUAL, "manual"));
  std::vector<std::string> guarded;
  const Irrigation::StartGuard already_started = [&](const std::string &slot, int32_t) {
    guarded.push_back(slot);
    return false;  // el turno horario ya se marcó: no debe repetirse
  };
  irrigation.tick(1000, arbiter, nullptr, nullptr, already_started);
  CHECK(guarded.empty());
  CHECK(irrigation.running());
  CHECK_EQ(irrigation.current_zone(), 1);
}

namespace {
// Controlador de temperatura con objetivos fijos por fase; sin objetivos, hereda los de la fase activa.
std::string controller_json(const char *id, const char *role, const char *direction,
                            const std::vector<std::pair<const char *, double>> &targets) {
  std::string list;
  for (const auto &t : targets) {
    if (!list.empty()) list += ",";
    list += R"({"phase":")" + std::string(t.first) + R"(","day":)" + std::to_string(t.second) +
            R"(,"night":)" + std::to_string(t.second) + "}";
  }
  return R"({"id":")" + std::string(id) + R"(","variable":"temp","source":{"op":"single","points":["clima"]},"band":1,"targets":[)" +
         list + R"(],"outputs":[{"role":")" + role + R"(","direction":")" + direction + R"("}]})";
}
}  // namespace

TEST_CASE("integración: una tabla de fases rechazada por choque no poda objetivos de controladores") {
  // dueno-fase-objetivos (podar objetivos de fases borradas) + dueno-objetivo-heredado (rechazar choques).
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "127.0.0.1", "clima"));
  CHECK(m.registry().confirm("clima", "clima", "cuarto", "clima", {{"sensor/Temperatura", "clima/temp", ""}}));
  const std::string controllers = R"({"controllers":[)" +
      // Igualar los objetivos nocturnos heredados evita el choque inicial con bandas ahora centradas.
      controller_json("calef", "calefactor", "raises", {{"vege", 21}, {"flora", 20}, {"secado", 18}}) + "," +
      // R4 (decisión 3): un ambiente nuevo con rol aire da 400; el que baja la T y hereda de la fase es un extractor.
      // El choque y todas las aserciones quedan iguales.
      controller_json("extr", "extractor", "lowers", {}) + "]}";
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", controllers, at(10, 0), 0).status, 200);

  const auto controllers_before = m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body;
  const auto phases_before = m.api("GET", "/cp/api/phases", "", "", at(10, 0), 0).body;
  JsonDocument phases;
  CHECK(!deserializeJson(phases, m.api("GET", "/cp/api/phases", "", "", at(10, 0), 0).body));
  JsonArray list = phases["phases"].as<JsonArray>();
  bool had_secado = false;
  for (size_t i = 0; i < list.size();) {
    if (list[i]["name"] == "secado") { list.remove(i); had_secado = true; continue; }
    if (list[i]["name"] == "vege") list[i]["day"]["temp"] = 20.0;  // el extractor hereda 20 y pisa al calefactor
    ++i;
  }
  CHECK(had_secado);
  std::string body;
  serializeJson(phases, body);
  const ApiResponse response = m.api("POST", "/cp/api/phases", "", body, at(10, 0), 0);
  CHECK_EQ(response.status, 400);
  CHECK(response.body.find("se pisan") != std::string::npos);
  CHECK_EQ(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body, controllers_before);
  CHECK_EQ(m.api("GET", "/cp/api/phases", "", "", at(10, 0), 0).body, phases_before);

  JsonDocument after;
  CHECK(!deserializeJson(after, m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body));
  bool secado_target = false;
  for (JsonObject c : after["controllers"].as<JsonArray>())
    if (c["id"] == "calef") {
      JsonArray targets = c["targets"];
      for (JsonObject t : targets)
        if (t["phase"] == "secado") secado_target = true;
    }
  CHECK(secado_target);
}
