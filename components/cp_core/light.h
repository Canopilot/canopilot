// Luces del cuarto: por horario de la fase o leídas con un sensor.
// En los dos modos genera "luces prendidas" / "luces apagadas" y prevé el próximo evento.
#pragma once
#include <cstdint>

#include "clock.h"
#include "phase.h"

namespace cp {

// Gracia de arranque para esperar una hora confiable antes de decidir por horario.
constexpr uint32_t kBootTimeGraceMs = 60000;

enum class LightMode : uint8_t { SCHEDULE, SENSOR };
enum class LightState : uint8_t { UNKNOWN, OFF, ON };
enum class LightEvent : uint8_t { NONE, TURNED_ON, TURNED_OFF };

struct LightSchedule {
  int32_t on_minute{kDefaultLightsOnMinute};
  int32_t minutes_on{0};  // 0 = nunca prenden, 1440 = siempre prendidas
};

LightSchedule schedule_of(const Phase &phase);
bool schedule_is_on(const LightSchedule &schedule, int32_t sec_of_day);
// Segundos desde sec_of_day hasta el próximo encendido/apagado del horario; -1 si no hay.
int32_t schedule_seconds_until_on(const LightSchedule &schedule, int32_t sec_of_day);
int32_t schedule_seconds_until_off(const LightSchedule &schedule, int32_t sec_of_day);

// Umbral con histéresis: prende con lux >= on_lux y apaga con lux <= off_lux (off_lux < on_lux).
// Por defecto, editable: prende con 1000 lx y apaga con 100 lx.
struct LightThresholds {
  float on_lux{1000.0f};
  float off_lux{100.0f};
};

class Light {
 public:
  void set_mode(LightMode mode);
  void set_schedule(const LightSchedule &schedule) { this->schedule_ = schedule; }
  void set_thresholds(const LightThresholds &thresholds) { this->thresholds_ = thresholds; }

  LightMode mode() const { return this->mode_; }
  LightState state() const { return this->state_; }
  const LightSchedule &schedule() const { return this->schedule_; }
  LightState scheduled_state(const WallTime &wall) const;
  bool waiting_for_time() const { return this->waiting_for_time_; }
  bool boot_time_grace() const { return this->boot_time_grace_; }
  bool waiting_for_time(const WallTime &wall) const {
    return this->mode_ == LightMode::SCHEDULE && (!wall.valid || wall.est);
  }

  // Un tick. Sin hora confiable, el horario sólo completa la franja que tenía un fin conocido.
  // En modo sensor, lux NaN indica dato vencido. La primera lectura fija el estado sin generar evento.
  LightEvent update(const WallTime &wall, uint32_t now_ms, float lux);

  // Próximo evento previsto, en segundos; -1 si no se puede prever.
  // Horario: sale de la fase y la hora. Sensor: último ciclo observado + 24 h.
  int32_t seconds_until_on(const WallTime &wall, uint32_t now_ms) const;
  int32_t seconds_until_off(const WallTime &wall, uint32_t now_ms) const;

  // Segundos desde que prendieron / apagaron las luces en este ciclo; -1 si no se sabe.
  int32_t seconds_since_on(const WallTime &wall, uint32_t now_ms) const;
  int32_t seconds_since_off(const WallTime &wall, uint32_t now_ms) const;

 private:
  LightEvent apply_(LightState next, uint32_t now_ms);
  uint32_t remaining_ms_(uint32_t now_ms) const;

  LightMode mode_{LightMode::SCHEDULE};
  LightSchedule schedule_;
  LightThresholds thresholds_;
  LightState state_{LightState::UNKNOWN};
  bool waiting_for_time_{false};
  bool boot_started_{false};
  bool has_trusted_time_{false};
  bool boot_time_grace_{false};
  bool boot_grace_done_{false};  // vencida: no se rearma aunque millis() dé la vuelta
  uint32_t boot_ms_{0};
  uint32_t last_trusted_ms_{0};
  int32_t last_trusted_sec_of_day_{0};
  uint32_t off_budget_ms_{0};
  bool lux_expired_{false};  // el último lux venció con estado fijado: la próxima lectura válida emite evento
  bool seen_on_{false};
  bool seen_off_{false};
  uint32_t last_on_ms_{0};
  uint32_t last_off_ms_{0};
};

}  // namespace cp
