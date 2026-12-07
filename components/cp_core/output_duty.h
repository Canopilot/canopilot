// Tiempo ON en ventana movil de 24 h: cobertura exacta, ON prorrateado en el borde. No mide potencia.
#pragma once
#include <cstddef>
#include <cstdint>

namespace cp {

constexpr uint32_t kDutyWindowMs = 24U * 60U * 60U * 1000U;
// Cubetas de 10 min con cobertura y ON por ciclo: memoria fija (~3.5 KiB por salida), sin heap.
// Con cubetas de 5 min el desglose por ciclo no entra en 4 KiB. Error de ON en el borde: <= 10 min
// de 24 h (menos de 0.7 puntos).
constexpr uint32_t kDutyBucketMs = 10U * 60U * 1000U;
// 144 cubetas llenan la ventana. Con los dos extremos parciales (el viejo recortado y el nuevo)
// hacen falta 145.
constexpr size_t kDutyBucketSlots = kDutyWindowMs / kDutyBucketMs + 1;

enum class DutyCycle : uint8_t { DAY, NIGHT, UNKNOWN };

// Photoperiod context effective at one monotonic observation. The previous context classifies
// the interval up to this observation; a changed phase or offset therefore applies forward only.
struct DutyTimeContext {
  bool valid{false};
  int64_t epoch_s{0};
  int32_t utc_offset_s{0};
  int32_t lights_on_minute{0};
  int32_t light_minutes{0};
};

struct DutyCycleTotal {
  uint32_t on_ms{0};
  uint32_t covered_ms{0};
};

struct DutyCycleSummary {
  DutyCycleTotal day;
  DutyCycleTotal night;
  DutyCycleTotal unknown;
};

class OutputDuty {
 public:
  void observe(bool on, uint32_t now_ms, DutyCycle cycle = DutyCycle::UNKNOWN);
  void observe(bool on, uint32_t now_ms, const DutyTimeContext &context);
  // live: sigue vigente la comunicacion del equipo. Tras un hueco hace falta
  // otro observe: un ping por si solo no confirma el estado perdido.
  void advance(uint32_t now_ms, bool live, DutyCycle cycle = DutyCycle::UNKNOWN);
  void advance(uint32_t now_ms, bool live, const DutyTimeContext &context);
  float percent() const;
  // Arranques OFF->ON observados con hora valida en el dia local del reloj. Un ON tras silencio o sin
  // hora no cuenta: el estado previo se perdio y no se sabe si arranco.
  uint32_t starts_today() const;
  DutyCycleSummary cycle_summary() const;
  // Tiempo prendido del día local `day` (WallTime::day), si es el día en curso o el anterior. Suma sólo lo visto con
  // hora continua y el equipo informando: un hueco o un reinicio cuentan como apagado. false si de ese día no hay nada.
  bool on_ms_of_day(int64_t day, uint32_t &on_ms) const;

 private:
  // Cubeta: tiempo cubierto y ON por ciclo (indice 0 DAY, 1 NIGHT, 2 UNKNOWN).
  struct Bucket {
    DutyCycleTotal by_cycle[3];
  };
  void clear_();
  void add_segment_(uint32_t duration, bool on, DutyCycle cycle);
  void trim_front_(uint32_t discard);
  void advance_time_(uint32_t now_ms, bool live, const DutyTimeContext &context);
  void credit_days_(int64_t start_local_ms, uint32_t duration, bool on);
  Bucket buckets_[kDutyBucketSlots]{};
  uint8_t head_{0};   // cubeta mas vieja
  uint8_t count_{0};  // cubetas en uso
  uint32_t covered_ms_{0};
  uint32_t on_ms_{0};
  uint32_t last_ms_{0};
  bool known_{false};
  bool on_{false};
  DutyCycle cycle_{DutyCycle::UNKNOWN};
  DutyTimeContext time_context_;
  uint32_t starts_{0};
  int64_t starts_day_{0};  // dia local (epoch + offset) al que pertenece starts_
  bool starts_day_known_{false};
  // Prendido por día local (aviso «a tope»): el día en curso y el anterior.
  int64_t day_{0};
  bool day_known_{false};
  uint32_t day_on_ms_{0};
  int64_t prev_day_{0};
  bool prev_known_{false};
  uint32_t prev_on_ms_{0};
};

}  // namespace cp
