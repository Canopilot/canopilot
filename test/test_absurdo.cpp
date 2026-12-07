// Valores absurdos que llegan como vigentes (no NaN): -40 °C, HR 0 % y CO2 0 ppm.
// Un NaN o un dato vencido ya apaga las salidas (test_controller, test_sin_lectura, test_control_seguridad).
// Estos casos fijan el arreglo: un dato fuera del rango plausible (signal_table.h) es NaN y no prende nada.
// HR 100 % no está aquí: es real con el aire saturado, así que ningún rango la separa de un dato bueno.
#include <cstdio>
#include <string>
#include <utility>

#include "fakes.h"
#include "harness.h"
#include "room.h"
#include "vpd.h"

using namespace cp;
using cptest::at;

namespace {

bool last_on(const cptest::FakeIo &io, const std::string &key) {
  auto v = io.to(key);
  return !v.empty() && v.back().on;
}

ControllerConfig termostato() {
  ControllerConfig c;
  c.id = "termo";
  c.variable = Variable::TEMP;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {22.0f, 22.0f}}};
  c.band = 1.0f;
  c.outputs = {{"calefactor", Direction::RAISES}};
  return c;
}

ControllerConfig vpd_deshumidificador() {
  ControllerConfig c;
  c.id = "vpd";
  c.variable = Variable::VPD;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {1.0f, 1.0f}}};
  c.band = 0.2f;
  c.outputs = {{"deshumidificador", Direction::RAISES}};  // el deshumidificador sube el VPD
  return c;
}

ControllerConfig hr(const char *role, Direction direction) {
  ControllerConfig c;
  c.id = std::string("hr-") + role;
  c.variable = Variable::RH;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {60.0f, 60.0f}}};
  c.band = 5.0f;
  c.outputs = {{role, direction}};
  return c;
}

ControllerConfig co2() {
  ControllerConfig c;
  c.id = "co2";
  c.variable = Variable::CO2;
  c.source = {SourceOp::SINGLE, {"gas"}};
  c.targets = {{"vege", {1000.0f, 1000.0f}}};
  c.band = 100.0f;
  c.outputs = {{"co2_valvula", Direction::RAISES}};
  return c;
}

// Un controlador, su rol y el equipo al que va.
RoomConfig cuarto(const ControllerConfig &c, const char *device) {
  RoomConfig r;
  r.roles = {{c.outputs[0].role, {device}}};
  r.controllers = {c};
  return r;
}

}  // namespace

TEST_CASE("absurdo: T = -40 °C fresca no prende el calefactor") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto(termostato(), "heat/out"));
  for (uint32_t ms = 0; ms <= 60000; ms += 1000) {
    r.on_sensor("clima1/temp", -40.0f, ms);
    r.tick(at(12, 0), ms);
  }
  std::printf("      calefactor con T=-40 durante 60 s: %s\n", last_on(io, "heat/out") ? "ON" : "OFF");
  CHECK(!last_on(io, "heat/out"));
}

TEST_CASE("absurdo: T = -40 °C da un VPD de casi 0 y prende el deshumidificador del VPD") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto(vpd_deshumidificador(), "deshumidificador/out"));
  for (uint32_t ms = 0; ms <= 60000; ms += 1000) {
    r.on_sensor("clima1/temp", -40.0f, ms);
    r.on_sensor("clima1/rh", 50.0f, ms);
    r.tick(at(12, 0), ms);
  }
  std::printf("      VPD con T=-40 y HR=50 %%: %.4f kPa; deshumidificador: %s\n", vpd_air_kpa(-40.0f, 50.0f),
              last_on(io, "deshumidificador/out") ? "ON" : "OFF");
  CHECK(!last_on(io, "deshumidificador/out"));
}

TEST_CASE("absurdo: HR 0 % fresca mantiene prendido el humidificador") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.configure(cuarto(hr("humidificador", Direction::RAISES), "hum/out"));
  for (uint32_t ms = 0; ms <= 600000; ms += 1000) {
    r.on_sensor("clima1/rh", 0.0f, ms);
    r.tick(at(12, 0), ms);
  }
  std::printf("      humidificador con HR=0 durante 10 min: %s\n", last_on(io, "hum/out") ? "ON" : "OFF");
  CHECK(!last_on(io, "hum/out"));
}

TEST_CASE("absurdo: CO2 0 ppm fresco no pulsa la valvula de CO2") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles = {{"co2_valvula", {"gas/valve"}}, {"luz", {"light/out"}}, {"extractor", {"fan/out"}}};
  cfg.controllers = {co2()};
  r.configure(cfg);
  for (uint32_t ms = 0; ms <= 1800000; ms += 1000) {
    r.on_device_state("light/out", true, at(12, 0), ms);
    r.on_device_state("fan/out", false, at(12, 0), ms);
    // El nodo publica el estado de la válvula: sin ese eco el master deja "corte pendiente" tras el primer OFF.
    r.on_device_state("gas/valve", last_on(io, "gas/valve"), at(12, 0), ms);
    r.on_sensor("gas/co2", 0.0f, ms);
    r.tick(at(12, 0), ms);
  }
  int pulsos = 0;
  for (const auto &q : io.to("gas/valve")) pulsos += q.on;
  std::printf("      CO2 0 ppm durante 30 min: %d pulsos de la valvula (el tope por hora del nodo va aparte)\n", pulsos);
  CHECK(pulsos == 0);
}

// Bordes de los rangos plausibles (signal_table.h): CO2 desde 20 ppm, T hasta 80 °C.
TEST_CASE("borde: CO2 19 ppm es sin dato") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.on_sensor("gas/co2", 19.0f, 1000);
  float v = 0.0f;
  CHECK(!r.signals().get("gas/co2", 1000, v));
}

TEST_CASE("borde: CO2 20 ppm es válido") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.on_sensor("gas/co2", 20.0f, 1000);
  float v = 0.0f;
  CHECK(r.signals().get("gas/co2", 1000, v));
  CHECK_NEAR(v, 20.0, 1e-4);
}

TEST_CASE("borde: CO2 150 ppm es válido") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.on_sensor("gas/co2", 150.0f, 1000);
  float v = 0.0f;
  CHECK(r.signals().get("gas/co2", 1000, v));
  CHECK_NEAR(v, 150.0, 1e-4);
}

TEST_CASE("borde: CO2 250 ppm es válido y el controlador de CO2 pulsa") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles = {{"co2_valvula", {"gas/valve"}}, {"luz", {"light/out"}}, {"extractor", {"fan/out"}}};
  cfg.controllers = {co2()};
  r.configure(cfg);
  for (uint32_t ms = 0; ms <= 1800000; ms += 1000) {
    r.on_device_state("light/out", true, at(12, 0), ms);
    r.on_device_state("fan/out", false, at(12, 0), ms);
    r.on_device_state("gas/valve", last_on(io, "gas/valve"), at(12, 0), ms);
    r.on_sensor("gas/co2", 250.0f, ms);
    r.tick(at(12, 0), ms);
  }
  float v = 0.0f;
  CHECK(r.signals().get("gas/co2", 1800000, v));
  CHECK_NEAR(v, 250.0, 1e-4);
  int pulsos = 0;
  for (const auto &q : io.to("gas/valve")) pulsos += q.on;
  std::printf("      CO2 250 ppm durante 30 min: %d pulsos de la valvula\n", pulsos);
  CHECK(pulsos > 0);
}

TEST_CASE("borde: T 79,9 °C es válida") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.on_sensor("clima1/temp", 79.9f, 1000);
  float v = 0.0f;
  CHECK(r.signals().get("clima1/temp", 1000, v));
  CHECK_NEAR(v, 79.9, 1e-3);
}

TEST_CASE("borde: T 85 °C es sin dato (arranque del DS18B20)") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  r.on_sensor("clima1/temp", 85.0f, 1000);
  float v = 0.0f;
  CHECK(!r.signals().get("clima1/temp", 1000, v));
}

TEST_CASE("absurdo: el rechazo explica el valor y recupera con una lectura válida") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  for (const auto &sample : std::vector<std::pair<std::string, float>>{{"clima1/temp", 150.0f}, {"clima1/rh", 130.0f}, {"gas/co2", -5.0f}}) {
    r.on_sensor(sample.first, sample.second, 1000);
    float value = 0;
    CHECK(!r.signals().get(sample.first, 1000, value));
    const auto found = r.alerts().active().find("lectura-invalida:" + sample.first);
    CHECK(found != r.alerts().active().end());
    if (found != r.alerts().active().end()) CHECK(found->second.text.find(sample.first) != std::string::npos);
  }
  r.on_sensor("clima1/temp", 25.0f, 2000);
  r.on_sensor("clima1/rh", 60.0f, 2000);
  r.on_sensor("gas/co2", 500.0f, 2000);
  CHECK(r.alerts().active().count("lectura-invalida:clima1/temp") == 0);
  CHECK(r.alerts().active().count("lectura-invalida:clima1/rh") == 0);
  CHECK(r.alerts().active().count("lectura-invalida:gas/co2") == 0);
}
