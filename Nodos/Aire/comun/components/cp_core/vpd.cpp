#include "vpd.h"

#include <cmath>

namespace cp {

namespace {

bool temp_ok(float t) { return std::isfinite(t) && t >= -40.0f && t <= 80.0f; }

}  // namespace

float saturation_vapor_pressure_kpa(float temp_c) {
  if (!temp_ok(temp_c))
    return NAN;
  return 0.61094f * std::exp(17.625f * temp_c / (temp_c + 243.04f));
}

float vpd_air_kpa(float temp_c, float rh_pct) {
  return vpd_leaf_kpa(temp_c, rh_pct, 0.0f);
}

float vpd_leaf_raw_kpa(float air_temp_c, float rh_pct, float leaf_offset_c) {
  if (!temp_ok(air_temp_c) || !std::isfinite(rh_pct) || !std::isfinite(leaf_offset_c))
    return NAN;
  const float leaf_c = air_temp_c + leaf_offset_c;
  if (!temp_ok(leaf_c))
    return NAN;
  const float rh = rh_pct < 0.0f ? 0.0f : (rh_pct > 100.0f ? 100.0f : rh_pct);
  const float actual = saturation_vapor_pressure_kpa(air_temp_c) * rh / 100.0f;
  return saturation_vapor_pressure_kpa(leaf_c) - actual;
}

float vpd_leaf_kpa(float air_temp_c, float rh_pct, float leaf_offset_c) {
  const float vpd = vpd_leaf_raw_kpa(air_temp_c, rh_pct, leaf_offset_c);
  if (!std::isfinite(vpd))
    return NAN;
  return vpd > 0.0f ? vpd : 0.0f;
}

float rh_for_vpd_pct(float temp_c, float vpd_kpa) {
  const float saturation = saturation_vapor_pressure_kpa(temp_c);
  if (!std::isfinite(saturation) || !std::isfinite(vpd_kpa) || vpd_kpa < 0.0f || vpd_kpa > saturation)
    return NAN;
  return (saturation - vpd_kpa) / saturation * 100.0f;
}

}  // namespace cp
