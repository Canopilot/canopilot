#include <ArduinoJson.h>

#include <string>
#include <vector>

#include "config_json.h"
#include "harness.h"

using namespace cp;

namespace {

// Controlador de CO2 con una sola salida; el resto del JSON es el mínimo que el codec exige.
std::string gas_con_salida(const std::string &salida) {
  return R"({"controllers":[{"id":"gas","variable":"co2","source":{"op":"single","points":["co2s"]},)"
         R"("band":100,"outputs":[)" +
         salida + R"(]}]})";
}

}  // namespace

TEST_CASE("codec de control: las claves de salida se leen y se escriben") {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, gas_con_salida(R"({"role":"co2","keys":["co2_valvula"]})")));
  std::vector<ControllerConfig> list;
  std::string error;
  CHECK(read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK(error.empty());
  CHECK_EQ(list.size(), 1u);
  if (list.size() != 1 || list[0].outputs.size() != 1) return;
  CHECK(list[0].outputs[0].keys.has_value());
  if (!list[0].outputs[0].keys.has_value()) return;
  CHECK_EQ(list[0].outputs[0].keys->size(), 1u);
  CHECK_EQ((*list[0].outputs[0].keys)[0], "co2_valvula");

  JsonDocument escrito;
  write_controllers(escrito.to<JsonObject>(), list);
  std::string crudo;
  serializeJson(escrito, crudo);
  CHECK(crudo.find(R"("keys":["co2_valvula"])") != std::string::npos);

  std::vector<ControllerConfig> otra;
  CHECK(read_controllers(escrito.as<JsonObjectConst>(), otra, error));
  CHECK_EQ(otra.size(), 1u);
  if (otra.size() != 1 || otra[0].outputs.size() != 1 || !otra[0].outputs[0].keys.has_value()) return;
  CHECK_EQ((*otra[0].outputs[0].keys)[0], "co2_valvula");
}

TEST_CASE("codec de control: claves de salida inválidas se rechazan") {
  const std::string casos[] = {
      gas_con_salida(R"({"role":"co2","keys":"co2_valvula"})"),
      gas_con_salida(R"({"role":"co2","keys":["co2_valvula","co2_valvula"]})"),
      gas_con_salida(R"({"role":"co2","keys":[""]})"),
  };
  for (const auto &caso : casos) {
    JsonDocument doc;
    CHECK(!deserializeJson(doc, caso));
    std::vector<ControllerConfig> list;
    std::string error;
    CHECK(!read_controllers(doc.as<JsonObjectConst>(), list, error));
    CHECK(!error.empty());
  }
}

TEST_CASE("codec de control: respaldo viejo con campos desconocidos se lee igual") {
  // Sin "keys" en la salida: todas las claves del rol. Campos que el codec no conoce se ignoran.
  const char *viejo =
      R"({"controllers":[{"id":"gas","name":"Gas","variable":"co2","source":{"op":"single","points":["co2s"]},)"
      R"("band":100,"enabled":false,"campo_futuro":{"x":1},"pulse_s":5,"wait_s":120,)"
      R"("outputs":[{"role":"co2","extra":true},{"role":"co2_valvula"}]}]})";
  JsonDocument doc;
  CHECK(!deserializeJson(doc, viejo));
  std::vector<ControllerConfig> list;
  std::string error;
  CHECK(read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK(error.empty());
  CHECK_EQ(list.size(), 1u);
  if (list.size() != 1) return;
  const ControllerConfig &c = list[0];
  CHECK_EQ(c.id, "gas");
  CHECK_EQ(c.name, "Gas");
  CHECK(c.variable == Variable::CO2);
  CHECK(!c.enabled);
  CHECK_EQ(c.pulse_ms, 5000u);
  CHECK_EQ(c.wait_ms, 120000u);
  CHECK_EQ(c.outputs.size(), 2u);
  if (c.outputs.size() != 2) return;
  CHECK_EQ(c.outputs[0].role, "co2");
  CHECK_EQ(c.outputs[1].role, "co2_valvula");
  CHECK(!c.outputs[0].keys.has_value());
  CHECK(!c.outputs[1].keys.has_value());

  JsonDocument escrito;
  write_controllers(escrito.to<JsonObject>(), list);
  std::string crudo;
  serializeJson(escrito, crudo);
  CHECK(crudo.find("\"keys\"") == std::string::npos);
  CHECK(crudo.find("campo_futuro") == std::string::npos);
}
