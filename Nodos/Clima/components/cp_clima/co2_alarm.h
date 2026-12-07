#pragma once
#include <cmath>
#include <cstddef>

// Alarma de CO2 con histéresis sobre las lecturas de todas las sondas. Entra con 5000 ppm o más en cualquiera.
// Sale sólo si todas las lecturas válidas bajan de 4000. Entre 4000 y 5000, y sin lecturas válidas, mantiene el estado.
namespace co2 {
inline bool alarm(bool prev, const float *ppm, size_t n) {
  constexpr float kOn = 5000.0f, kOff = 4000.0f;
  bool any_valid = false, any_high = false, all_low = true;
  for (size_t i = 0; i < n; ++i) {
    if (std::isnan(ppm[i])) continue;  // NaN no cuenta como lectura
    any_valid = true;
    if (ppm[i] >= kOn) any_high = true;
    if (ppm[i] >= kOff) all_low = false;
  }
  if (any_high) return true;
  if (prev && any_valid && all_low) return false;
  return prev;
}
}  // namespace co2
