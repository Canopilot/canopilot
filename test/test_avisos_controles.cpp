// GET /alerts dice qué controles intervienen sobre salidas (controls): la guardia de CO2 y el corte
// por puerta. Cada uno con armed (configurado y con lectura vigente), outputs (las salidas de gas sobre las que actúa) y
// last: su última acción desde el arranque, en RAM (null si no hubo).
#include <string>
#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
constexpr uint32_t kT0 = 1000000U;

JsonDocument alerts(Master &m, uint32_t ms) {
  JsonDocument d;
  deserializeJson(d, m.api("GET", "/cp/api/alerts", "", "", at(10, 0), ms).body);
  return d;
}
JsonObjectConst control(const JsonDocument &d, const char *id) {
  for (JsonObjectConst c : d["controls"].as<JsonArrayConst>())
    if (std::string(c["id"] | "") == id) return c;
  return JsonObjectConst();
}
}  // namespace

TEST_CASE("avisos controles: sin gas no hay controles que intervengan") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  m.room().configure(RoomConfig{});
  const JsonDocument d = alerts(m, kT0);
  CHECK(d["controls"].is<JsonArrayConst>());
  CHECK_EQ(d["controls"].size(), 0U);
}

TEST_CASE("avisos controles: guardia de CO2 y corte por puerta, armados con lectura y con su última acción") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":1})", at(10, 0), 0).status, 200);
  RoomConfig cfg;
  cfg.roles["co2_valvula"] = {"gas1/valvula"};
  cfg.roles["puerta"] = {"clima1/puerta"};
  m.room().configure(cfg);

  JsonDocument d = alerts(m, kT0);
  JsonObjectConst guard = control(d, "co2_guard");
  JsonObjectConst door = control(d, "door_cut");
  CHECK(!guard.isNull());
  CHECK(!door.isNull());
  CHECK(!guard["armed"].as<bool>());  // sin lectura de CO2
  CHECK(!door["armed"].as<bool>());   // la puerta nunca informó
  CHECK_EQ(guard["outputs"].size(), 1U);
  CHECK_EQ(std::string(guard["outputs"][0] | ""), "gas1/valvula");
  CHECK_EQ(std::string(door["outputs"][0] | ""), "gas1/valvula");
  CHECK(guard["last"].isNull());
  CHECK(door["last"].isNull());

  m.room().on_sensor("clima1/co2", 800.0f, kT0, at(10, 0));
  m.room().on_sensor("clima1/puerta", 0.0f, kT0, at(10, 0));
  m.tick(at(10, 0), kT0 + 1000U);
  d = alerts(m, kT0 + 1000U);
  CHECK(control(d, "co2_guard")["armed"].as<bool>());
  CHECK(control(d, "door_cut")["armed"].as<bool>());
  CHECK(control(d, "door_cut")["last"].isNull());

  // La puerta abierta más de 1 min corta el gas: la última acción del corte es «bloqueó por puerta».
  m.room().on_sensor("clima1/puerta", 1.0f, kT0 + 2000U, at(10, 0));
  m.room().on_sensor("clima1/co2", 800.0f, kT0 + 63000U, at(10, 1));
  m.tick(at(10, 1, 3), kT0 + 63000U);
  d = alerts(m, kT0 + 65000U);
  door = control(d, "door_cut");
  CHECK(!door["last"].isNull());
  CHECK_EQ(std::string(door["last"]["action"] | ""), "block");
  CHECK_EQ(std::string(door["last"]["cause"] | ""), "puerta");
  CHECK_EQ(door["last"]["age_s"].as<uint32_t>(), 2U);
  CHECK(control(d, "co2_guard")["last"].isNull());  // la guardia no actuó

  // Al cerrarla se suelta: la última acción pasa a «soltó».
  m.room().on_sensor("clima1/puerta", 0.0f, kT0 + 70000U, at(10, 1, 10));
  m.room().on_sensor("clima1/co2", 800.0f, kT0 + 70000U, at(10, 1, 10));
  m.tick(at(10, 1, 10), kT0 + 70000U);
  d = alerts(m, kT0 + 70000U);
  CHECK_EQ(std::string(control(d, "door_cut")["last"]["action"] | ""), "release");
}
