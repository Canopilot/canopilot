#include "lighting.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace cp {

void Lighting::configure(const LightingSetup &setup) {
  if (setup.mode != this->setup_.mode || setup.sensor_key != this->setup_.sensor_key) {
    this->last_lux_state_ = LightState::UNKNOWN;
    this->last_lux_on_day_.reset();
  }
  if (setup.mode != this->setup_.mode) this->drop_power_gap_();
  this->setup_ = setup;
  this->light_.set_mode(setup.mode);
  this->light_.set_thresholds(setup.thresholds);
}

void Lighting::set_schedule(const LightSchedule &schedule) {
  const LightSchedule &prior = this->light_.schedule();
  // Un nodo sin master sigue con el horario anterior: puede apagar cuando éste pide luz.
  if (schedule.on_minute != prior.on_minute || schedule.minutes_on != prior.minutes_on) this->drop_power_gap_();
  this->light_.set_schedule(schedule);
}

LightEvent Lighting::sense(const WallTime &wall, uint32_t now_ms, float lux, const Phase &active) {
  if (!this->boot_started_) {
    this->boot_started_ = true;
    this->boot_ms_ = now_ms;
  }
  const bool waiting = this->light_.waiting_for_time();
  const LightState prior = this->light_.state();
  const LightEvent event = this->light_.update(wall, now_ms, lux);
  if (waiting && !this->light_.waiting_for_time() && this->light_.state() == LightState::ON) {
    if (prior == LightState::OFF) this->rule_level_hold_ = false;
    this->level_reapply_ = true;
  }
  if (this->setup_.mode == LightMode::SENSOR) {
    // Una muestra vencida o entre umbrales no confirma un cambio de franja.
    if (lux >= this->setup_.thresholds.on_lux) {
      if (wall.valid && this->last_lux_state_ != LightState::ON) this->last_lux_on_day_ = wall.day;
      this->last_lux_state_ = LightState::ON;
    } else if (lux <= this->setup_.thresholds.off_lux) {
      this->last_lux_state_ = LightState::OFF;
    }
  }
  // El primer sample no emite TURNED_ON: el nivel se reaplica al ver la fase, y de nuevo al prender.
  if (event == LightEvent::TURNED_ON) {
    this->rule_level_hold_ = false;
    this->level_reapply_ = true;
  }
  if (active.name != this->level_phase_ || active.light_pct != this->level_pct_seen_) {
    if (this->level_pct_seen_ != -2) this->rule_level_hold_ = false;
    this->level_phase_ = active.name;
    this->level_pct_seen_ = active.light_pct;
    this->level_reapply_ = true;
  }
  this->step_phase_override_(event, wall);
  return event;
}

int64_t Lighting::next_schedule_off(const WallTime &wall) const {
  if (this->setup_.mode != LightMode::SCHEDULE || !wall.valid || wall.est) return 0;
  const int32_t left = schedule_seconds_until_off(this->light_.schedule(), wall.sec_of_day);
  if (left < 0) return 0;
  return wall.epoch_s + (left == 0 ? kSecondsPerDay : left);
}

// El nivel temporal termina con el apagado por horario, corte o no el mantenimiento la luz. El flanco no alcanza: si pasó
// con el master caído, suspendido o sin hora, lo dice la fecha guardada. Mover el horario mueve la fecha.
void Lighting::step_phase_override_(LightEvent event, const WallTime &wall) {
  if (this->phase_override_pct_ < 1 || this->setup_.mode != LightMode::SCHEDULE || !wall.valid || wall.est) return;
  if (event == LightEvent::TURNED_OFF ||
      (this->phase_override_until_s_ > 0 && wall.epoch_s >= this->phase_override_until_s_)) {
    this->ended_override_pct_ = this->phase_override_pct_;
    this->set_phase_override(-1);
    return;
  }
  this->phase_override_until_s_ = this->next_schedule_off(wall);
}

int32_t Lighting::ramp_day(const Phase &phase, const WallTime &wall) {
  if (this->setup_.mode == LightMode::SCHEDULE) {
    if (wall.valid) this->last_ramp_wall_ = wall;
    return phase_ramp_day(phase, wall.valid ? wall : this->last_ramp_wall_);
  }
  int32_t start = 0;
  if (!this->last_lux_on_day_ || !parse_phase_date(phase.started_on, start)) return 0;
  return std::max<int32_t>(0, *this->last_lux_on_day_ - start);
}

bool Lighting::power_wanted_now(const WallTime &wall, uint32_t now_ms) const {
  if (this->maintenance_ || this->setup_.mode != LightMode::SCHEDULE || this->light_.waiting_for_time()) return false;
  const LightState state = this->light_.state();
  if (state == LightState::ON) return true;
  if (state != LightState::OFF || !this->advance_known_) return false;
  const int32_t until = this->light_.seconds_until_on(wall, now_ms);
  return until >= 0 && static_cast<double>(until) <= this->advance_s_;
}

bool Lighting::lit_for(const WallTime &wall, int64_t seconds) const {
  if (this->setup_.mode != LightMode::SCHEDULE || this->light_.scheduled_state(wall) != LightState::ON) return false;
  const LightSchedule &schedule = this->light_.schedule();
  if (schedule.minutes_on >= 1440) return true;
  return schedule.minutes_on * 60 - schedule_seconds_until_off(schedule, wall.sec_of_day) >= seconds;
}

LightPowerStep Lighting::plan_power(const LightPowerView &power, const WallTime &wall, uint32_t now_ms) {
  this->track_power_gap_(wall, now_ms);
  // Sin dimmer, la alimentación es la luz: el horario la prende.
  const bool managed = power.listed && !power.blocked && !this->maintenance_ &&
                       this->setup_.mode == LightMode::SCHEDULE && !this->light_.waiting_for_time();
  bool force = managed && this->power_wanted_now(wall, now_ms);
  // La gracia termina con el primer reporte o al vencer; no se rearma por silencio ni por rollover.
  if (power.known || ms_since(this->boot_ms_, now_ms) >= kLightPowerObservationWaitMs) this->boot_wait_ = false;
  this->power_waiting_ = managed && !power.known && this->boot_wait_;
  force = force && !this->power_waiting_;
  this->power_force_on_ = force;
  this->power_dimmer_ = power.has_dimmer;
  // De noche, la alimentación queda prendida sólo con dimmer que baje las lámparas a cero y sensor de luz que vea si
  // fallan (un DIM cortado las lleva al 100 %). Si no, se corta al terminar la rampa del atardecer: el horario la
  // prende y la apaga como un timer, y ningún sensor es requisito.
  if (this->light_.state() != LightState::OFF) {
    this->off_seen_ = false;
  } else if (!this->off_seen_) {
    this->off_seen_ = true;
    this->off_since_ms_ = now_ms;
  }
  const uint32_t ramp_s = this->ramp_s_ != 0 ? this->ramp_s_ : kLightRampDefaultS;
  const uint32_t cut_after_ms = power.has_dimmer ? ramp_s * 1000U + kLightPowerCutMarginMs : 0;
  this->power_night_off_ = power.listed && !(power.has_dimmer && power.watched) && !this->maintenance_ &&
                           this->setup_.mode == LightMode::SCHEDULE && !this->light_.waiting_for_time() &&
                           !this->power_waiting_ && !force && this->off_seen_ &&
                           ms_since(this->off_since_ms_, now_ms) >= cut_after_ms;
  // Un silencio no es un corte: la alimentación que se vio prendida se da por prendida hasta que un reporte diga
  // lo contrario. Si no, un nodo mudo (o un master ahogado) dejaba el dimmer en «Preparando luces» y la sala a
  // oscuras (2026-12-04). Nunca vista, cuenta como apagada.
  if (power.known) this->power_last_on_ = power.on;
  const bool power_off = power.known ? !power.on : !this->power_last_on_;
  const bool was_preparing = this->preparing_;
  this->preparing_ = force && power.has_dimmer && !this->maintenance_ && power_off;
  LightPowerStep step;
  step.prepared = was_preparing && !this->preparing_ && !this->light_.waiting_for_time();
  if (step.prepared) this->level_reapply_ = true;
  step.dispatch_power = this->maintenance_ || force || this->power_night_off_;
  step.dispatch_lights = this->maintenance_;
  return step;
}

bool Lighting::shape(const LightOutput &output, bool pending_off, Resolution &r) const {
  const bool rule_off = r.known && !r.on && (r.owner == Owner::RULE || r.cause.rfind("regla:", 0) == 0);
  // El arranque no toca el dimmer hasta saber si ya tenía alimentación. Un corte de regla sigue mandando.
  if (this->power_waiting_ && output.dimmer && !rule_off && !pending_off) return false;
  const auto impose = [&r](bool on, const char *cause) {
    r.known = true;
    r.on = on;
    r.owner = Owner::BASE;
    r.claimant.clear();
    r.cause = cause;
  };
  if (this->maintenance_ && output.blocked) {
    impose(false, output.dimmer ? "Alimentación cortada (mantenimiento) · Reanudar"
                                : "Alimentación cortada (mantenimiento)");
  } else if ((output.blocked || output.dimmer) && this->light_.boot_time_grace()) {
    // Gracia de arranque: el horario no reclama y lo que nadie manda queda como está (ni «sin hora» ni «sin dueño»).
    // Un OFF de manual o de regla (r.known) y un corte pendiente siguen saliendo. Un ON no sale: el despacho anota
    // sent_ antes de send_, y con eso command_allowed lo tomaría por una luz ya prendida.
    // La alimentación sin dueño nunca se apaga sola (como de noche).
    if (r.known && r.on) return false;
    if (!r.known && (output.power || !pending_off)) return false;
  } else if ((output.blocked || output.dimmer) && this->blocks_on(output.already_on) && (r.known ? r.on : !output.power)) {
    impose(false, "luz:horario sin hora");
    r.owner = Owner::CONTROLLER;
  } else if (this->preparing_ && output.dimmer && r.on) {
    impose(false, "Preparando luces");
  } else if (output.power && !this->maintenance_) {
    // Un OFF de regla queda como base con causa "regla:…", o como reclamo con plazo (Owner::RULE).
    // Preparar no lo pisa: la fuga y un corte pedido mandan más que el adelanto.
    if (this->power_force_on_ && !rule_off) impose(true, this->power_dimmer_ ? "preparar luces" : "luz:horario");
    else if (this->power_night_off_ && !r.known) impose(false, "luz:horario");  // un manual o una regla mandan más
    else if (!r.known) return false;  // con dimmer y sensor, de noche la alimentación queda como está
  }
  // Mientras no se sepa quién la apagó en el hueco, un ON pisaría un corte hecho en el equipo.
  return !(output.power && r.on && this->power_gap_.open && !pending_off);
}

bool Lighting::set_maintenance(bool on) {
  if (on == this->maintenance_) return false;
  this->maintenance_ = on;
  this->power_gap_.open = false;
  if (!on) this->level_reapply_ = true;
  return true;
}

void Lighting::track_power_gap_(const WallTime &wall, uint32_t now_ms) {
  const int64_t ran = ms_since(this->power_event_ms_, now_ms) / 1000U;
  const int64_t utc = wall.epoch_s - this->power_event_.epoch_s;
  const int64_t local = (static_cast<int64_t>(wall.day) - this->power_event_.day) * 86400 + wall.sec_of_day -
                        this->power_event_.sec_of_day;
  if (!wall.valid || wall.est || std::llabs(utc - ran) > kPowerGapClockSlackS ||
      std::llabs(local - ran) > kPowerGapClockSlackS)
    this->drop_power_gap_();
  if (ms_since(this->power_gap_.since_ms, now_ms) >= kPowerGapWaitMs) this->power_gap_.open = false;
}

bool Lighting::note_power_stream(uint32_t connection, const WallTime &wall, uint32_t now_ms, bool lamps) {
  if (connection == 0) return false;
  const bool fresh = connection != this->power_conn_;
  this->track_power_gap_(wall, now_ms);
  if (fresh) {
    // Otra caída con el hueco sin decidir es el mismo hueco: empieza donde empezó, y OFF y uptime se esperan de nuevo.
    const bool same = this->power_gap_.open;
    const int64_t from = same ? this->power_gap_.from : this->power_event_.epoch_s;
    this->power_gap_ = PowerGap{};
    this->power_gap_.since_ms = now_ms;
    this->power_gap_.from = from;
    this->power_gap_.open = lamps && (same || this->power_seen_on_) && !this->power_cmd_off_ && !this->maintenance_ &&
                            this->power_steady_ && this->lit_for(wall, wall.epoch_s - from);
    this->power_conn_ = connection;
    this->power_seen_on_ = false;
    this->power_master_off_ = false;
  }
  this->power_event_ = wall;
  this->power_event_ms_ = now_ms;
  this->power_steady_ = wall.valid && !wall.est;
  return fresh && this->maintenance_;
}

bool Lighting::decide_power_gap_() {
  PowerGap &gap = this->power_gap_;
  if (!gap.open || !gap.off || gap.boot == 0) return false;
  gap.open = false;  // una sola vez por conexión
  if (gap.boot + kPowerGapBootMarginS > gap.from) return false;
  this->maintenance_ = true;
  return true;
}

bool Lighting::note_power_uptime(float up_s) {
  if (!this->power_gap_.open || this->power_gap_.boot != 0 || !std::isfinite(up_s) || up_s < 0.0f) return false;
  this->power_gap_.boot = this->power_event_.epoch_s - static_cast<int64_t>(up_s);
  return this->decide_power_gap_();
}

bool Lighting::note_power_report(bool has_power, bool on) {
  if (!has_power || this->power_conn_ == 0) return false;
  if (on) {
    // Con un OFF del master en camino, es el estado de antes.
    if (!this->power_master_off_) this->power_seen_on_ = true;
    this->power_gap_.open = false;
    return false;
  }
  // Sólo un OFF que sigue a un ON informado puede ser un corte a mano. El nodo repite el OFF mientras escalona las
  // lámparas (hasta 3 min después de la orden): ese ya se contó, y no vuelve a cortar lo que se acaba de reanudar.
  const bool was_on = this->power_seen_on_;
  this->power_seen_on_ = false;
  this->power_master_off_ = false;  // el OFF pedido ya llegó
  if (this->power_gap_.open) {
    this->power_gap_.off = true;
    return this->decide_power_gap_();
  }
  if (!was_on || this->maintenance_) return false;
  this->maintenance_ = true;
  return true;
}

void Lighting::track_manual_level(bool any) {
  if (this->manual_level_was_ && !any) this->level_reapply_ = true;
  this->manual_level_was_ = any;
}

void Lighting::set_phase_override(int pct, int64_t until_s) {
  this->phase_override_until_s_ = pct >= 1 ? until_s : 0;
  if (pct == this->phase_override_pct_) return;
  this->phase_override_pct_ = pct;
  this->level_reapply_ = true;
}

LightLevel Lighting::automatic_level(const Phase &active) const {
  if (this->rule_level_hold_ && this->rule_level_pct_ >= 1) return LightLevel{this->rule_level_pct_, "regla"};
  if (this->setup_.mode == LightMode::SCHEDULE && this->light_.state() == LightState::ON) {
    if (this->phase_override_pct_ >= 1) return LightLevel{this->phase_override_pct_, "temporal"};
    if (active.light_pct >= 1) return LightLevel{active.light_pct, "fase"};
  }
  return LightLevel{};
}

}  // namespace cp
