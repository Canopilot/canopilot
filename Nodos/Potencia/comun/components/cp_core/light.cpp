#include "light.h"

#include <cmath>

#include "tod.h"

namespace cp {

namespace {

int32_t wrap_day_s(int64_t seconds) {
  int64_t s = seconds % kSecondsPerDay;
  return static_cast<int32_t>(s < 0 ? s + kSecondsPerDay : s);
}

bool schedule_cycles(const LightSchedule &schedule) {
  return schedule.minutes_on > 0 && schedule.minutes_on < kMinutesPerDay;
}

int32_t start_s(const LightSchedule &schedule) { return schedule.on_minute * 60; }
int32_t end_s(const LightSchedule &schedule) { return wrap_day_s(start_s(schedule) + schedule.minutes_on * 60); }

// Segundos hasta que se repita un evento observado hace `elapsed_ms`, suponiendo ciclo de 24 h.
int32_t until_next_day(uint32_t elapsed_ms) {
  const int32_t elapsed_s = static_cast<int32_t>((elapsed_ms / 1000U) % static_cast<uint32_t>(kSecondsPerDay));
  return kSecondsPerDay - elapsed_s;
}

}  // namespace

LightSchedule schedule_of(const Phase &phase) { return LightSchedule{phase.lights_on_minute, phase.light_minutes}; }

bool schedule_is_on(const LightSchedule &schedule, int32_t sec_of_day) {
  if (schedule.minutes_on <= 0)
    return false;
  if (schedule.minutes_on >= kMinutesPerDay)
    return true;
  return wrap_day_s(sec_of_day - start_s(schedule)) < schedule.minutes_on * 60;
}

int32_t schedule_seconds_until_on(const LightSchedule &schedule, int32_t sec_of_day) {
  if (!schedule_cycles(schedule))
    return -1;
  return wrap_day_s(start_s(schedule) - sec_of_day);
}

int32_t schedule_seconds_until_off(const LightSchedule &schedule, int32_t sec_of_day) {
  if (!schedule_cycles(schedule))
    return -1;
  return wrap_day_s(end_s(schedule) - sec_of_day);
}

void Light::set_mode(LightMode mode) {
  if (mode == this->mode_)
    return;
  this->mode_ = mode;
  // El estado del otro modo no vale: la próxima lectura lo vuelve a fijar sin inventar un evento.
  this->state_ = LightState::UNKNOWN;
  this->lux_expired_ = false;
  this->waiting_for_time_ = false;
  this->boot_time_grace_ = false;
  this->off_budget_ms_ = 0;
}

LightEvent Light::update(const WallTime &wall, uint32_t now_ms, float lux) {
  if (!this->boot_started_) {
    this->boot_started_ = true;
    this->boot_ms_ = now_ms;
  }
  if (this->mode_ == LightMode::SCHEDULE) {
    if (this->waiting_for_time(wall)) {
      if (!this->waiting_for_time_) this->seen_off_ = false;
      this->waiting_for_time_ = true;
      this->boot_time_grace_ = !this->has_trusted_time_ && !this->boot_grace_done_ &&
                               ms_since(this->boot_ms_, now_ms) < kBootTimeGraceMs;
      if (!this->boot_time_grace_) this->boot_grace_done_ = true;
      if (this->boot_time_grace_) return LightEvent::NONE;
      const uint32_t elapsed = ms_since(this->last_trusted_ms_, now_ms);
      const uint32_t remaining = this->remaining_ms_(now_ms);
      if (remaining > 0) {
        const int32_t estimated_s = wrap_day_s(this->last_trusted_sec_of_day_ + elapsed / 1000U);
        if (!schedule_cycles(this->schedule_) || !schedule_is_on(this->schedule_, estimated_s)) {
          this->off_budget_ms_ = elapsed;
        } else {
          const uint32_t until_off =
              static_cast<uint32_t>(schedule_seconds_until_off(this->schedule_, estimated_s)) * 1000U;
          const uint32_t shorter = until_off < remaining ? until_off : remaining;
          this->off_budget_ms_ = elapsed + shorter;
        }
        if (this->remaining_ms_(now_ms) > 0) return LightEvent::NONE;
      }
      this->off_budget_ms_ = 0;
      if (ms_since(this->last_off_ms_, now_ms) >= kSecondsPerDay * 1000U) this->seen_off_ = false;
      return this->apply_(LightState::OFF, now_ms);
    }
    // Al volver la hora se fija la franja real sin simular flancos de un reloj discontinuo.
    if (this->waiting_for_time_) this->state_ = LightState::UNKNOWN;
    this->waiting_for_time_ = false;
    this->boot_time_grace_ = false;
    this->has_trusted_time_ = true;
    const LightState next = this->scheduled_state(wall);
    this->last_trusted_ms_ = now_ms;
    this->last_trusted_sec_of_day_ = wrap_day_s(wall.sec_of_day);
    this->off_budget_ms_ = next == LightState::ON && schedule_cycles(this->schedule_)
        ? static_cast<uint32_t>(schedule_seconds_until_off(this->schedule_, wall.sec_of_day)) * 1000U : 0;
    return this->apply_(next, now_ms);
  }

  if (!std::isfinite(lux)) {
    // Un lux vencido con estado fijado: la vuelta emite evento. Sin lectura previa (arranque), no.
    if (this->state_ != LightState::UNKNOWN)
      this->lux_expired_ = true;
    this->state_ = LightState::UNKNOWN;
    return LightEvent::NONE;
  }
  if (lux >= this->thresholds_.on_lux)
    return this->apply_(LightState::ON, now_ms);
  if (lux <= this->thresholds_.off_lux)
    return this->apply_(LightState::OFF, now_ms);
  // Entre los dos umbrales se queda como estaba; sin lectura previa arranca apagada, sin evento (conservador).
  if (this->state_ == LightState::UNKNOWN)
    return this->apply_(LightState::OFF, now_ms);
  return LightEvent::NONE;
}

LightState Light::scheduled_state(const WallTime &wall) const {
  if (!wall.valid) return LightState::UNKNOWN;
  return schedule_is_on(this->schedule_, wall.sec_of_day) ? LightState::ON : LightState::OFF;
}

LightEvent Light::apply_(LightState next, uint32_t now_ms) {
  if (next == this->state_)
    return LightEvent::NONE;
  // Sólo el arranque fija sin evento; tras un lux vencido, la vuelta sí emite.
  const bool first = this->state_ == LightState::UNKNOWN && !this->lux_expired_;
  this->state_ = next;
  this->lux_expired_ = false;
  if (first)
    return LightEvent::NONE;
  if (next == LightState::ON) {
    this->seen_on_ = true;
    this->last_on_ms_ = now_ms;
    return LightEvent::TURNED_ON;
  }
  this->seen_off_ = true;
  this->last_off_ms_ = now_ms;
  return LightEvent::TURNED_OFF;
}

uint32_t Light::remaining_ms_(uint32_t now_ms) const {
  const uint32_t elapsed = ms_since(this->last_trusted_ms_, now_ms);
  return elapsed < this->off_budget_ms_ ? this->off_budget_ms_ - elapsed : 0;
}

int32_t Light::seconds_until_on(const WallTime &wall, uint32_t now_ms) const {
  if (this->mode_ == LightMode::SCHEDULE)
    return this->waiting_for_time(wall) ? -1 : schedule_seconds_until_on(this->schedule_, wall.sec_of_day);
  return this->seen_on_ ? until_next_day(ms_since(this->last_on_ms_, now_ms)) : -1;
}

int32_t Light::seconds_until_off(const WallTime &wall, uint32_t now_ms) const {
  if (this->mode_ == LightMode::SCHEDULE) {
    if (!this->waiting_for_time(wall)) return schedule_seconds_until_off(this->schedule_, wall.sec_of_day);
    return this->off_budget_ms_ > 0 ? static_cast<int32_t>((this->remaining_ms_(now_ms) + 999U) / 1000U) : -1;
  }
  return this->seen_off_ ? until_next_day(ms_since(this->last_off_ms_, now_ms)) : -1;
}

int32_t Light::seconds_since_on(const WallTime &wall, uint32_t now_ms) const {
  if (this->mode_ == LightMode::SCHEDULE) {
    if (this->waiting_for_time(wall) || !schedule_cycles(this->schedule_) || !schedule_is_on(this->schedule_, wall.sec_of_day))
      return -1;
    return wrap_day_s(wall.sec_of_day - start_s(this->schedule_));
  }
  if (this->state_ != LightState::ON || !this->seen_on_)
    return -1;
  return static_cast<int32_t>(ms_since(this->last_on_ms_, now_ms) / 1000U);
}

int32_t Light::seconds_since_off(const WallTime &wall, uint32_t now_ms) const {
  if (this->mode_ == LightMode::SCHEDULE && !this->waiting_for_time(wall)) {
    if (!schedule_cycles(this->schedule_) || schedule_is_on(this->schedule_, wall.sec_of_day))
      return -1;
    return wrap_day_s(wall.sec_of_day - end_s(this->schedule_));
  }
  if (this->state_ != LightState::OFF || !this->seen_off_)
    return -1;
  return static_cast<int32_t>(ms_since(this->last_off_ms_, now_ms) / 1000U);
}

}  // namespace cp
