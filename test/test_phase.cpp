#include <cmath>
#include "harness.h"
#include "phase.h"
#include "vpd.h"

using namespace cp;

TEST_CASE("fases: presets de SISTEMA 5.2 (vege 18/6, flora 12/12, secado apagada)") {
  PhaseTable table;
  const Phase *vege = table.find("vege");
  const Phase *flora = table.find("flora");
  const Phase *secado = table.find("secado");
  CHECK(vege != nullptr && flora != nullptr && secado != nullptr);
  if (vege == nullptr || flora == nullptr || secado == nullptr)
    return;

  CHECK_EQ(vege->light_minutes, 18 * 60);
  CHECK_EQ(flora->light_minutes, 12 * 60);
  CHECK_EQ(secado->light_minutes, 0);
  CHECK_NEAR(vege->day.temp_c, 25.0, 1e-6);
  CHECK_NEAR(vege->night.temp_c, 21.0, 1e-6);
  CHECK_NEAR(flora->night.temp_c, 20.0, 1e-6);
  CHECK_NEAR(secado->day.rh_pct, 60.0, 1e-6);
  // Default: todas prenden a las 06:00.
  CHECK_EQ(vege->lights_on_minute, 6 * 60);
  CHECK_EQ(flora->lights_on_minute, 6 * 60);
  CHECK_EQ(table.active().name, std::string("vege"));
}

TEST_CASE("fases: se editan y se agregan") {
  PhaseTable table;
  Phase flora = *table.find("flora");
  flora.lights_on_minute = 20 * 60;
  flora.day.temp_c = 26.5f;
  CHECK(table.upsert(flora));
  CHECK_EQ(table.find("flora")->lights_on_minute, 20 * 60);
  CHECK_NEAR(table.find("flora")->day.temp_c, 26.5, 1e-6);

  Phase hongos;
  hongos.name = "hongos";
  hongos.light_minutes = 8 * 60;
  CHECK(table.upsert(hongos));
  CHECK_EQ(table.phases().size(), 4U);
  CHECK(table.activate("hongos"));
  CHECK_EQ(table.active().name, std::string("hongos"));
}

TEST_CASE("fases: rechaza valores imposibles y no borra la activa") {
  PhaseTable table;
  Phase bad = *table.find("vege");
  bad.light_minutes = 25 * 60;
  CHECK(!table.upsert(bad));
  bad = *table.find("vege");
  bad.lights_on_minute = -5;
  CHECK(!table.upsert(bad));
  Phase unnamed;
  CHECK(!table.upsert(unnamed));

  CHECK(!table.remove("vege"));  // es la activa
  CHECK(table.remove("secado"));
  CHECK(!table.activate("secado"));
  CHECK(!table.activate("no-existe"));
}

TEST_CASE("fases: de fábrica vege y flora van por VPD (los T/HR de antes, a 0,1 kPa) y secado por HR") {
  PhaseTable table;
  const Phase *vege = table.find("vege");
  const Phase *flora = table.find("flora");
  const Phase *secado = table.find("secado");
  CHECK(vege->day.by == HumidityBy::VPD);
  CHECK(vege->night.by == HumidityBy::VPD);
  CHECK(flora->day.by == HumidityBy::VPD);
  CHECK(flora->night.by == HumidityBy::VPD);
  CHECK(secado->day.by == HumidityBy::RH);
  CHECK(secado->night.by == HumidityBy::RH);
  CHECK_NEAR(vege->day.vpd_kpa, 1.1, 1e-6);    // 25 °C y 65 %
  CHECK_NEAR(vege->night.vpd_kpa, 0.9, 1e-6);  // 21 °C y 65 %
  CHECK_NEAR(flora->day.vpd_kpa, 1.6, 1e-6);   // 25 °C y 50 %
  CHECK_NEAR(flora->night.vpd_kpa, 1.2, 1e-6);  // 20 °C y 50 %
  CHECK_NEAR(secado->day.rh_pct, 60.0, 1e-6);
}

TEST_CASE("fases: la humedad que no se fija se deriva de la temperatura objetivo") {
  const ClimateSetpoint by_vpd = setpoint_by_vpd(25.0f, 1.1f);
  CHECK_NEAR(setpoint_vpd(by_vpd), 1.1, 1e-6);
  CHECK_NEAR(setpoint_rh(by_vpd), 65.2, 0.1);  // "≈ 65 % a 25 °C"
  const ClimateSetpoint by_rh = setpoint_by_rh(25.0f, 62.0f);
  CHECK_NEAR(setpoint_rh(by_rh), 62.0, 1e-6);
  CHECK_NEAR(setpoint_vpd(by_rh), vpd_air_kpa(25.0f, 62.0f), 1e-5);
  // ida y vuelta
  CHECK_NEAR(rh_for_vpd_pct(25.0f, vpd_air_kpa(25.0f, 62.0f)), 62.0, 1e-3);
  CHECK(std::isnan(rh_for_vpd_pct(200.0f, 1.0f)));
  CHECK(std::isnan(rh_for_vpd_pct(25.0f, NAN)));
}

TEST_CASE("fases: una fase por VPD sin VPD válido no se guarda") {
  PhaseTable table;
  Phase p = *table.find("flora");
  p.day.vpd_kpa = NAN;
  CHECK(!table.upsert(p));
  p.day.vpd_kpa = 0.0f;
  CHECK(!table.upsert(p));
  p.day.vpd_kpa = 9.0f;
  CHECK(!table.upsert(p));
  p.day.vpd_kpa = 1.4f;
  CHECK(table.upsert(p));
}
