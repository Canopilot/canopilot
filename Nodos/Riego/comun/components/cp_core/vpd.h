// Déficit de presión de vapor (VPD). Entradas imposibles dan NaN, nunca un 0 que parezca un dato.
#pragma once

namespace cp {

// Presión de vapor de saturación sobre agua, kPa. Magnus-Tetens con las constantes de
// Alduchov y Eskridge (1996). NaN fuera de [-40, 80] °C.
float saturation_vapor_pressure_kpa(float temp_c);

// VPD del aire, kPa. La HR se recorta a [0, 100]: sht4x puede reportar 100,3 %.
float vpd_air_kpa(float temp_c, float rh_pct);

// VPD de hoja con la hoja `leaf_offset_c` grados respecto del aire (default 0 = VPD del aire).
// Negativo se recorta a 0: es condensación sobre la hoja, no un VPD.
float vpd_leaf_kpa(float air_temp_c, float rh_pct, float leaf_offset_c);
// Mismo cálculo sin el recorte a 0: negativo o 0 = la hoja está mojada (conteo de hoja mojada).
float vpd_leaf_raw_kpa(float air_temp_c, float rh_pct, float leaf_offset_c);

// La HR (%) que da ese VPD de aire a esa temperatura: la inversa de vpd_air_kpa. NaN con entradas
// imposibles o un VPD que la HR no puede dar (negativo o mayor que la presión de saturación).
float rh_for_vpd_pct(float temp_c, float vpd_kpa);

}  // namespace cp
