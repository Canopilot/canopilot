#pragma once
#include <cmath>
#include <cstdint>
#include "co2_probe.h"

// Freno de la calibración a aire libre. Calibrar deja la lectura actual en 400 ppm: hecho con el
// cuarto enriquecido, el sensor pasa a leer bajo, da permiso y corre la alarma. El botón también llega por REST sin
// clave, así que el nodo decide solo: la lectura tiene que estar dentro de [kCalibMinPpm, kCalibMaxPpm] y no moverse
// más de kCalibBandPpm durante el tiempo que pide el sensor. Sin ESPHome: el mismo código corre en tests/calib_test.cpp.
namespace co2 {
constexpr float kCalibMinPpm = 350.0f;   // aire libre ~420 ppm; debajo, sensor corrido o roto
constexpr float kCalibMaxPpm = 550.0f;   // un cuarto cerrado de noche o a medio ventilar no pasa
constexpr float kCalibBandPpm = 100.0f;  // máximo - mínimo de la racha (±50 ppm)
// Tiempo estable que pide cada sensor antes de calibrar. MH-Z19B: más de 20 min a 400 ppm (hoja de datos de Winsen).
// SCD4x: más de 3 min midiendo (comentario de perform_forced_calibration en el driver). SCD30 y S8: sin dato, 3 min.
constexpr uint32_t kCalibStableMs = 3u * 60u * 1000u;
constexpr uint32_t kCalibStableMhz19Ms = 20u * 60u * 1000u;

// Veredicto: a los 90 s de una calibración aceptada, la última lectura tiene que estar en 400 ppm +-75.
constexpr uint32_t kCalibCheckMs = 90u * 1000u;
constexpr float kCalibTargetPpm = 400.0f;
constexpr float kCalibVerdictTolPpm = 75.0f;

// Lo que muestra el text_sensor "Calibracion CO2" y lo que se guarda en NVS como familia*10+estado.
enum class CalibState : uint8_t { kSinCalibrar = 0, kOk = 1, kNoTomo = 2 };

inline uint32_t calib_encode(Family family, CalibState state) {
  return static_cast<uint32_t>(family) * 10u + static_cast<uint32_t>(state);
}
// Al arrancar, el estado guardado sólo vale si la familia guardada es la detectada. Sin sensor, o cambió el sensor: sin calibrar.
inline CalibState calib_restore(uint32_t stored, Family detected) {
  if (detected == Family::NONE || stored / 10u != static_cast<uint32_t>(detected)) return CalibState::kSinCalibrar;
  switch (stored % 10u) {
    case 1: return CalibState::kOk;
    case 2: return CalibState::kNoTomo;
    default: return CalibState::kSinCalibrar;
  }
}
// NaN (sin lectura) da false en la comparación: no tomo.
inline CalibState calib_verdict(float ppm) {
  return std::fabs(ppm - kCalibTargetPpm) <= kCalibVerdictTolPpm ? CalibState::kOk : CalibState::kNoTomo;
}
inline const char *calib_text(CalibState state) {
  switch (state) {
    case CalibState::kOk: return "ok";
    case CalibState::kNoTomo: return "no tomo";
    default: return "sin calibrar";
  }
}

class CalibGate {
 public:
  // Cada lectura de CO2 publicada. NaN (timeout) o fuera de rango cortan la racha.
  void feed(float ppm, uint32_t now_ms) {
    if (!std::isfinite(ppm) || ppm < kCalibMinPpm || ppm > kCalibMaxPpm) {
      running_ = false;
      return;
    }
    last_ = ppm;
    if (running_) {
      const float lo = ppm < min_ ? ppm : min_, hi = ppm > max_ ? ppm : max_;
      if (hi - lo <= kCalibBandPpm) {
        min_ = lo;
        max_ = hi;
        return;
      }
    }
    running_ = true;  // racha nueva desde esta lectura
    start_ms_ = now_ms;
    min_ = max_ = ppm;
  }
  // nullptr = se puede calibrar; si no, el motivo para el log.
  const char *refuse(uint32_t now_ms, uint32_t needed_ms) const {
    if (!running_) return "la lectura no esta entre 350 y 550 ppm (o no hay lectura)";
    if (now_ms - start_ms_ < needed_ms) return "la lectura todavia no estuvo estable (+-50 ppm) el tiempo que pide el sensor";
    return nullptr;
  }
  uint32_t stable_ms(uint32_t now_ms) const { return running_ ? now_ms - start_ms_ : 0; }
  float last() const { return last_; }

 private:
  bool running_{false};
  uint32_t start_ms_{0};
  float min_{0}, max_{0}, last_{NAN};
};
}  // namespace co2
