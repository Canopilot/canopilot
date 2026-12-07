#include <cmath>

#include "controller.h"
#include "harness.h"
#include "signal_table.h"
#include "vpd.h"

using namespace cp;

// Presión de vapor del agua, CRC Handbook of Chemistry and Physics, 85.ª ed. (Lide, 2004), pp. 6-8,
// tal como la reproduce https://en.wikipedia.org/wiki/Vapour_pressure_of_water (leída 2026-09-13).
namespace {
struct Row {
  float temp_c;
  float kpa;
};
const Row CRC_TABLE[] = {{10.0f, 1.2281f}, {15.0f, 1.7056f}, {20.0f, 2.3388f},
                         {25.0f, 3.1690f}, {30.0f, 4.2455f}, {35.0f, 5.6267f}};
}  // namespace

TEST_CASE("vpd: presión de saturación contra la tabla CRC (85.ª ed.), error < 0,5 %") {
  for (const Row &row : CRC_TABLE)
    CHECK_NEAR(saturation_vapor_pressure_kpa(row.temp_c), row.kpa, row.kpa * 0.005);
}

TEST_CASE("vpd: VPD del aire contra la tabla CRC (es · (1 - HR))") {
  CHECK_NEAR(vpd_air_kpa(25.0f, 60.0f), 3.1690 * 0.40, 3.1690 * 0.40 * 0.005);
  CHECK_NEAR(vpd_air_kpa(20.0f, 65.0f), 2.3388 * 0.35, 2.3388 * 0.35 * 0.005);
  CHECK_NEAR(vpd_air_kpa(30.0f, 50.0f), 4.2455 * 0.50, 4.2455 * 0.50 * 0.005);
  // Hoja 2 °C más fría que el aire a 25 °C / 60 %: es(23) - 0,6 · es(25).
  CHECK_NEAR(vpd_leaf_kpa(25.0f, 60.0f, -2.0f), saturation_vapor_pressure_kpa(23.0f) - 0.6f * saturation_vapor_pressure_kpa(25.0f),
             1e-4);
}

TEST_CASE("vpd: entradas imposibles dan NaN, nunca un 0 que parezca dato") {
  CHECK(std::isnan(vpd_air_kpa(NAN, 50.0f)));
  CHECK(std::isnan(vpd_air_kpa(25.0f, NAN)));
  CHECK(std::isnan(vpd_air_kpa(120.0f, 50.0f)));
  CHECK_NEAR(vpd_air_kpa(25.0f, 100.3f), 0.0, 1e-6);  // sht4x puede pasar de 100 %: se recorta
}

TEST_CASE("señal: vence a los 180 s sin dato y NaN cuenta como sin dato") {
  SignalTable signals;
  float v = 0.0f;
  signals.set("clima1/temp", 24.5f, 1000);
  CHECK(signals.get("clima1/temp", 1000 + 180000, v));
  CHECK_NEAR(v, 24.5, 1e-6);
  CHECK(!signals.get("clima1/temp", 1000 + 180001, v));
  signals.set("clima1/temp", NAN, 200000);
  CHECK(!signals.get("clima1/temp", 200000, v));
  CHECK(!signals.get("no-existe/temp", 0, v));
}

TEST_CASE("señal: la vuelta de millis no resucita un dato vencido (T22)") {
  SignalTable signals;
  float v = 0.0f;
  const uint32_t t0 = 0xFFFFFF00U;
  signals.set("clima1/rh", 55.0f, t0);
  const uint32_t after_wrap = t0 + 60000U;  // ya dio la vuelta
  CHECK(signals.get("clima1/rh", after_wrap, v));
  signals.sweep(t0 + 181000U);
  CHECK(!signals.get("clima1/rh", t0 + 181000U, v));
  // 49,7 días después millis vuelve a valer t0: sin el sweep parecería recién leído.
  CHECK(!signals.get("clima1/rh", t0, v));
}

TEST_CASE("fuente: sensor A, sensor B, promedio, mínimo, máximo y diferencia") {
  SignalTable signals;
  signals.set("a/temp", 24.0f, 0);
  signals.set("b/temp", 27.0f, 0);
  float v = 0.0f;
  CHECK(source_value(signals, {SourceOp::SINGLE, {"a"}}, Variable::TEMP, 0, v));
  CHECK_NEAR(v, 24.0, 1e-6);
  CHECK(source_value(signals, {SourceOp::SINGLE, {"b"}}, Variable::TEMP, 0, v));
  CHECK_NEAR(v, 27.0, 1e-6);
  CHECK(source_value(signals, {SourceOp::AVERAGE, {"a", "b"}}, Variable::TEMP, 0, v));
  CHECK_NEAR(v, 25.5, 1e-6);
  CHECK(source_value(signals, {SourceOp::MIN, {"a", "b"}}, Variable::TEMP, 0, v));
  CHECK_NEAR(v, 24.0, 1e-6);
  CHECK(source_value(signals, {SourceOp::MAX, {"a", "b"}}, Variable::TEMP, 0, v));
  CHECK_NEAR(v, 27.0, 1e-6);
  CHECK(source_value(signals, {SourceOp::DIFF, {"a", "b"}}, Variable::TEMP, 0, v));
  CHECK_NEAR(v, -3.0, 1e-6);
}

TEST_CASE("fuente: el promedio sigue con un sensor vivo; sin ninguno, o sin uno de la diferencia, está vencida") {
  SignalTable signals;
  signals.set("a/rh", 60.0f, 0);
  signals.set("b/rh", 50.0f, 0);
  signals.set("b/rh", NAN, 1000);  // el B dejó de reportar
  float v = 0.0f;
  CHECK(source_value(signals, {SourceOp::AVERAGE, {"a", "b"}}, Variable::RH, 1000, v));
  CHECK_NEAR(v, 60.0, 1e-6);
  CHECK(!source_value(signals, {SourceOp::DIFF, {"a", "b"}}, Variable::RH, 1000, v));
  CHECK(!source_value(signals, {SourceOp::SINGLE, {"b"}}, Variable::RH, 1000, v));
  CHECK(!source_value(signals, {SourceOp::AVERAGE, {"a", "b"}}, Variable::RH, 1000 + 181000, v));
}

TEST_CASE("fuente: VPD por punto sale de la T y la HR del mismo sensor") {
  SignalTable signals;
  signals.set("a/temp", 25.0f, 0);
  signals.set("a/rh", 60.0f, 0);
  signals.set("b/temp", 25.0f, 0);  // b sin HR: no aporta VPD
  float v = 0.0f;
  CHECK(source_value(signals, {SourceOp::AVERAGE, {"a", "b"}}, Variable::VPD, 0, v));
  CHECK_NEAR(v, vpd_air_kpa(25.0f, 60.0f), 1e-6);
}
