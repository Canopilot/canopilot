// El tiempo entra a cp_core por acá: millis() monótono y la hora local con su validez.
#pragma once
#include <cstdint>

namespace cp {

constexpr int32_t kSecondsPerDay = 86400;

// Hora local de pared. Sin hora válida (arranque sin red ni RTC) los campos no significan nada.
struct WallTime {
  bool valid{false};
  int64_t epoch_s{0};     // segundos UTC
  int32_t sec_of_day{0};  // segundos desde la medianoche local, [0, 86400)
  int32_t day{0};         // número de día local (cambia a la medianoche local)
  // Hora estimada por el master sin SNTP al arrancar (última guardada + uptime). valid sigue en true.
  bool est{false};
};

class Clock {
 public:
  virtual ~Clock() = default;
  // Milisegundos desde el arranque. Da la vuelta a los 49,7 días: restar siempre con ms_since().
  virtual uint32_t millis() const = 0;
  virtual WallTime now() const = 0;
};

// Tiempo transcurrido entre dos lecturas de millis(), correcto aunque el contador haya dado la vuelta.
inline uint32_t ms_since(uint32_t earlier, uint32_t now) { return now - earlier; }

}  // namespace cp
