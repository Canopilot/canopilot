#include "controller.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "clock.h"

namespace cp {

std::vector<std::string> source_members(const SignalTable &signals, const Source &source, Variable variable,
                                        uint32_t now_ms, float leaf_offset_c) {
  std::vector<std::string> members;
  for (const auto &point : source.points) {
    float value = NAN;
    if (!signals.point_value(point, variable, now_ms, value, leaf_offset_c)) continue;
    members.push_back(point);
    if (source.op == SourceOp::FIRST) break;  // el respaldo sólo entra si el principal no tiene dato
  }
  return members;
}

bool source_value(const SignalTable &signals, const Source &source, Variable variable, uint32_t now_ms,
                  float &out, float leaf_offset_c, bool unclamped) {
  if (source.points.empty())
    return false;

  if (source.op == SourceOp::SINGLE)
    return signals.point_value(source.points[0], variable, now_ms, out, leaf_offset_c, unclamped);

  if (source.op == SourceOp::FIRST) {
    for (const auto &point : source.points)
      if (signals.point_value(point, variable, now_ms, out, leaf_offset_c, unclamped)) return true;
    return false;
  }

  if (source.op == SourceOp::DIFF) {
    float a = 0.0f;
    float b = 0.0f;
    if (source.points.size() < 2 || !signals.point_value(source.points[0], variable, now_ms, a, leaf_offset_c, unclamped) ||
        !signals.point_value(source.points[1], variable, now_ms, b, leaf_offset_c, unclamped))
      return false;
    out = a - b;
    return std::isfinite(out);
  }

  int count = 0;
  double acc = 0.0;
  for (const auto &point : source.points) {
    float v = 0.0f;
    if (!signals.point_value(point, variable, now_ms, v, leaf_offset_c, unclamped))
      continue;
    if (count == 0) {
      acc = static_cast<double>(v);
    } else if (source.op == SourceOp::AVERAGE) {
      acc += static_cast<double>(v);
    } else if (source.op == SourceOp::MIN) {
      acc = v < acc ? v : acc;
    } else {
      acc = v > acc ? v : acc;
    }
    count++;
  }
  if (count == 0)
    return false;
  out = static_cast<float>(source.op == SourceOp::AVERAGE ? acc / static_cast<double>(count) : acc);
  return std::isfinite(out);
}

const char *to_string(ControllerWhy why) {
  switch (why) {
    case ControllerWhy::DISABLED:
      return "disabled";
    case ControllerWhy::NO_TARGET:
      return "no_target";
    case ControllerWhy::PHASE_BY_VPD:
      return "phase_by_vpd";
    case ControllerWhy::PHASE_BY_RH:
      return "phase_by_rh";
    case ControllerWhy::BAD_BAND:
      return "bad_band";
    case ControllerWhy::NO_DATA:
      return "no_data";
    case ControllerWhy::IN_BAND:
      return "in_band";
    case ControllerWhy::DEMAND:
      return "demand";
    case ControllerWhy::CO2_LIGHTS_OFF:
      return "co2_lights_off";
    case ControllerWhy::CO2_EXHAUST:
      return "co2_exhaust";
    case ControllerWhy::CO2_WAIT:
      return "co2_wait";
    case ControllerWhy::OUT_OF_BAND:
      return "out_of_band";
  }
  return "?";
}

// Aplica sólo las franjas que la regla toca; una casilla que hereda sigue heredando.
static void put_target_(std::vector<PhaseTarget> &targets, const std::string &phase, const DayNight &target) {
  for (auto &pt : targets) {
    if (pt.phase == phase) {
      if (std::isfinite(target.day)) pt.target.day = target.day;
      if (std::isfinite(target.night)) pt.target.night = target.night;
      return;
    }
  }
  targets.push_back(PhaseTarget{phase, target});
}

Controller::Controller(ControllerConfig config, uint32_t no_data_grace_ms)
    : config_(std::move(config)), on_(config_.outputs.size(), false), no_data_grace_ms_(no_data_grace_ms) {
  this->base_targets_ = this->config_.targets;
}

void Controller::inherit_state(const Controller &previous, bool same_measurement) {
  if (previous.config_.id != this->config_.id || previous.config_.variable != this->config_.variable)
    return;
  for (size_t i = 0; i < this->config_.outputs.size(); i++) {
    const ControllerOutput &mine = this->config_.outputs[i];
    for (size_t j = 0; j < previous.config_.outputs.size(); j++) {
      const ControllerOutput &theirs = previous.config_.outputs[j];
      if (theirs.role == mine.role && theirs.direction == mine.direction) {
        this->on_[i] = previous.on_[j];
        break;
      }
    }
  }
  this->today_ = previous.today_;
  this->today_day_ = previous.today_day_;
  this->counted_minute_ = previous.counted_minute_;
  this->counted_slot_ = previous.counted_slot_;
  this->missing_data_ = previous.missing_data_;
  this->no_data_since_ms_ = previous.no_data_since_ms_;
  this->had_data_ = previous.had_data_;
  this->co2_stage_ = previous.co2_stage_;
  this->co2_stage_since_ms_ = previous.co2_stage_since_ms_;
  this->co2_pulse_len_ms_ = previous.co2_pulse_len_ms_;
  // El promedio de la medición sigue si mide lo mismo: sin sus muestras, el primer paso decidiría con una lectura suelta.
  // Uno que estaba deshabilitado empieza de cero: lo que juntó antes de la pausa ya no es la sala de ahora.
  if (same_measurement && this->config_.avg_ms > 0 && previous.config_.enabled && this->config_.enabled &&
      previous.config_.source.op == this->config_.source.op &&
      previous.config_.source.points == this->config_.source.points)
    this->avg_samples_ = previous.avg_samples_;
  // Ciclo fijo: siguen el integrador, los equipos y la fase. Con otro sentido el integrador no significa lo mismo; con
  // otro largo de ciclo sólo cambia la fase, que vuelve a empezar.
  if (this->cycling_() && previous.cycling_() &&
      this->config_.outputs.front().direction == previous.config_.outputs.front().direction) {
    this->units_ = previous.units_;
    this->integral_ = previous.integral_;
    this->duty_ = previous.duty_;
    this->far_ = previous.far_;
    this->cycle_running_ = previous.cycle_running_ && previous.config_.cycle_ms == this->config_.cycle_ms;
    this->last_begin_ms_ = previous.last_begin_ms_;
    this->error_sum_ = previous.error_sum_;
    this->error_ms_ = previous.error_ms_;
    this->error_at_ms_ = previous.error_at_ms_;
  }
  // Un objetivo de regla sigue vigente tras un guardado: pisa el de la config guardada para su fase.
  this->rule_targets_ = previous.rule_targets_;
  for (const auto &pt : this->rule_targets_) put_target_(this->config_.targets, pt.phase, pt.target);
}

void Controller::set_target(const std::string &phase, const DayNight &target) {
  put_target_(this->rule_targets_, phase, target);
  put_target_(this->config_.targets, phase, target);
}

void Controller::rename_phase(const std::string &from, const std::string &to) {
  for (auto *targets : {&this->config_.targets, &this->rule_targets_})
    for (auto &pt : *targets)
      if (pt.phase == from) pt.phase = to;
}

void Controller::clear_rule_targets() {
  this->rule_targets_.clear();
  this->config_.targets = this->base_targets_;
}

bool Controller::target_for_(const ControllerContext &ctx, float &target, ControllerWhy &why) const {
  why = ControllerWhy::NO_TARGET;
  if (ctx.phase == nullptr)
    return false;
  // Sin saber si hay luz (arranque sin hora) rige el objetivo de noche.
  const bool day = ctx.light == LightState::ON;
  for (const auto &pt : this->config_.targets) {
    if (pt.phase == ctx.phase->name) {
      target = day ? pt.target.day : pt.target.night;
      if (std::isfinite(target)) return true;
      // El CO2 que inyecta de noche sin objetivo de noche sigue con el de día (la fase no tiene objetivo de CO2).
      if (!day && this->config_.variable == Variable::CO2 && this->config_.co2_night && std::isfinite(pt.target.day)) {
        target = pt.target.day;
        return true;
      }
      break;  // una casilla vacia hereda esta franja de la fase
    }
  }
  const ClimateSetpoint sp = phase_setpoint(*ctx.phase, day, ctx.ramp_day);
  if (this->config_.variable == Variable::TEMP) {
    target = sp.temp_c;
    return true;
  }
  // La franja fija una sola humedad: el controlador de la otra no toma nada de la fase.
  if (this->config_.variable == Variable::RH) {
    if (sp.by != HumidityBy::RH) {
      why = ControllerWhy::PHASE_BY_VPD;
      return false;
    }
    target = sp.rh_pct;
    return true;
  }
  if (this->config_.variable == Variable::VPD) {
    if (sp.by != HumidityBy::VPD) {
      why = ControllerWhy::PHASE_BY_RH;
      return false;
    }
    target = sp.vpd_kpa;
    return true;
  }
  return false;
}

bool Controller::target_in(const Phase &phase, bool day, float &target, int32_t ramp_day) const {
  ControllerContext ctx;
  ctx.phase = &phase;
  ctx.light = day ? LightState::ON : LightState::OFF;
  ctx.ramp_day = ramp_day;
  ControllerWhy why = ControllerWhy::NO_TARGET;
  return this->target_for_(ctx, target, why);
}

void Controller::all_off_(ControllerStep &step, uint32_t now_ms) {
  step.demands.clear();
  for (size_t i = 0; i < this->config_.outputs.size(); i++) {
    this->on_[i] = false;
    step.demands.push_back(OutputDemand{this->config_.outputs[i].role, false});
  }
  this->co2_stage_ = Co2Stage::IDLE;
  for (CycleUnit &unit : this->units_) {
    if (unit.on) unit.since_ms = now_ms;
    unit.on = false;
  }
  this->far_ = 0;
  this->cycle_running_ = false;
  this->error_sum_ = 0.0f;
  this->error_ms_ = 0;
  this->error_at_ms_.reset();
}

uint32_t Controller::co2_pulse_left_ms(uint32_t now_ms) const {
  if (this->co2_stage_ != Co2Stage::PULSE) return 0;
  const uint32_t elapsed = ms_since(this->co2_stage_since_ms_, now_ms);
  return elapsed >= this->co2_pulse_len_ms_ ? 0 : this->co2_pulse_len_ms_ - elapsed;
}

uint32_t co2_pulse_ms(const ControllerConfig &config, float value, float target) {
  const uint32_t lo = config.pulse_ms, hi = config.pulse_max_ms;
  if (hi <= lo) return lo;
  const float span = target - kCo2AmbientPpm;
  float k = span > 0.0f ? (target - value) / span : 1.0f;
  if (!(k > 0.0f)) k = 0.0f;  // también NaN
  if (k > 1.0f) k = 1.0f;
  return lo + static_cast<uint32_t>(std::lround(k * static_cast<float>(hi - lo)));
}

// Día de pared nuevo: el minuto ya contado se olvida (el reloj vuelve a 0). Los conteos no: los parte la luz.
void Controller::roll_day_(const ControllerContext &ctx) {
  if (ctx.wall_day < 0 || ctx.wall_day == this->today_day_)
    return;
  this->today_day_ = ctx.wall_day;
  this->counted_minute_ = -1;
}

// Empieza una franja: la anterior de esa franja queda guardada y la nueva cuenta desde cero. Va en cada paso y no
// sólo al contar: el CO2 sin inyección de noche no cuenta minutos, y sin ver la noche el día nuevo seguía sumando al viejo.
void Controller::roll_slot_(const ControllerContext &ctx) {
  if (ctx.wall_day < 0 || ctx.sec_of_day < 0)
    return;
  const bool dia = ctx.light == LightState::ON;
  if (this->counted_slot_ >= 0 && this->counted_slot_ != (dia ? 1 : 0)) {
    DayCount &cur = dia ? this->today_.day : this->today_.night;
    (dia ? this->today_.last_day : this->today_.last_night) = cur;
    cur = DayCount{};
  }
  this->counted_slot_ = dia ? 1 : 0;
}

// Un minuto con dato suma una sola vez: el primer tick con dato de ese minuto. Sin hora válida no suma.
void Controller::count_minute_(const ControllerContext &ctx, bool in_band) {
  if (ctx.wall_day < 0 || ctx.sec_of_day < 0)
    return;
  const int32_t minute = ctx.sec_of_day / 60;
  if (minute == this->counted_minute_)
    return;
  this->counted_minute_ = minute;
  DayCount &slot = ctx.light == LightState::ON ? this->today_.day : this->today_.night;
  slot.total++;
  if (in_band)
    slot.in++;
}

float Controller::average_(float value, uint32_t now_ms) {
  if (this->avg_samples_.empty() || ms_since(this->avg_samples_.back().at_ms, now_ms) >= kAvgSamplePeriodMs)
    this->avg_samples_.push_back({now_ms, value});
  // Ventana abierta por la izquierda: una muestra de avg_ms exactos ya no cuenta. Con muestra cada 10 s y 600 s
  // son 60 muestras, las 5 vueltas de un ciclo de 120 s.
  while (ms_since(this->avg_samples_.front().at_ms, now_ms) >= this->config_.avg_ms) this->avg_samples_.pop_front();
  float sum = 0.0f;
  for (const AvgSample &s : this->avg_samples_) sum += s.value;
  return sum / static_cast<float>(this->avg_samples_.size());
}

bool Controller::cycling_() const {
  const auto &outputs = this->config_.outputs;
  if (this->config_.cycle_ms == 0 || this->config_.variable == Variable::CO2 || outputs.empty()) return false;
  for (const ControllerOutput &o : outputs)
    if (o.direction != outputs.front().direction) return false;
  return true;
}

// Los equipos de este tick: el que sigue conserva su estado. Uno nuevo hereda lo que pedía su salida por histéresis
// sólo si recién se prende el modo; si se sumó después, entra apagado.
void Controller::sync_units_(const ControllerContext &ctx) {
  const bool first = this->units_.empty();
  std::vector<CycleUnit> next;
  for (size_t i = 0; i < this->config_.outputs.size(); i++) {
    const std::string &role = this->config_.outputs[i].role;
    const std::vector<CycleEquipment> equipment =
        i < ctx.equipment.size() ? ctx.equipment[i] : std::vector<CycleEquipment>(1);
    for (const CycleEquipment &e : equipment) {
      CycleUnit unit;
      const auto known = std::find_if(this->units_.begin(), this->units_.end(),
                                      [&](const CycleUnit &u) { return u.role == role && u.key == e.key; });
      if (known != this->units_.end()) {
        unit = *known;
      } else {
        unit.role = role;
        unit.key = e.key;
        unit.on = first && this->on_[i];
        unit.since_ms = ctx.now_ms;
        unit.anchor_ms = ctx.now_ms - this->config_.cycle_ms;  // su ciclo empieza apenas le toque
      }
      unit.min_run_ms = std::max(kCycleMinMs, e.min_run_ms);
      unit.min_rest_ms = std::max(kCycleMinMs, e.min_rest_ms);
      next.push_back(std::move(unit));
    }
  }
  this->units_ = std::move(next);
}

// Un arranque espera la pausa mínima y un ciclo entero desde el arranque anterior: nunca más de 60/ciclo por hora.
bool Controller::can_start_(const CycleUnit &unit, uint32_t now_ms) const {
  return ms_since(unit.since_ms, now_ms) >= unit.min_rest_ms && !unit.started;
}

void Controller::switch_unit_(CycleUnit &unit, bool on, uint32_t now_ms) {
  if (on == unit.on) return;
  if (on ? !this->can_start_(unit, now_ms) : ms_since(unit.since_ms, now_ms) < unit.min_run_ms) return;
  unit.on = on;
  unit.since_ms = now_ms;
  if (on) {
    unit.started = true;
    unit.start_ms = now_ms;
  }
}

// Largo de la tanda. Menos que el mínimo se acumula para el ciclo siguiente; cerca del ciclo entero no se corta: una
// pausa más corta que la mínima se redondea a la mínima o a ninguna, la que quede más cerca.
uint32_t Controller::plan_run_(CycleUnit &unit) const {
  const uint32_t cycle = this->config_.cycle_ms;
  const uint32_t asked =
      static_cast<uint32_t>(std::lround(this->duty_ * static_cast<float>(cycle / 1000U))) * 1000U + unit.carry_ms;
  unit.carry_ms = 0;
  if (asked < unit.min_run_ms) {
    unit.carry_ms = asked;
    return 0;
  }
  const uint32_t longest = std::max(cycle - std::min(cycle, unit.min_rest_ms), unit.min_run_ms);
  if (asked <= longest) return asked;
  return asked + unit.min_rest_ms / 2U >= cycle ? cycle : longest;
}

void Controller::update_duty_() {
  const float gain = static_cast<float>(kCycleGainRefMs) / static_cast<float>(this->config_.cycle_ms);
  const float error = std::clamp(this->error_sum_ * 1000.0f / static_cast<float>(this->error_ms_), -1.0f, 1.0f);
  this->integral_ = std::clamp(this->integral_ + kCycleKi * gain * error, 0.0f, 1.0f);
  this->duty_ = std::clamp(this->integral_ + kCycleKp * gain * error, 0.0f, 1.0f);
  this->error_sum_ = 0.0f;
  this->error_ms_ = 0;
}

bool Controller::step_cycle_(const ControllerContext &ctx, float error, float reading_error, ControllerStep &step) {
  const uint32_t now = ctx.now_ms, cycle = this->config_.cycle_ms;
  this->sync_units_(ctx);
  if (this->units_.empty()) return false;  // ninguna salida tiene un equipo asignado
  for (CycleUnit &unit : this->units_)
    if (unit.started && ms_since(unit.start_ms, now) >= cycle) unit.started = false;

  // El error medio se junta también lejos: si no, un equipo que entra y sale de «lejos» no corrige nunca su duty.
  // Un hueco sin dato cuenta como mucho la espera sin dato.
  if (this->error_at_ms_) {
    const uint32_t dt = std::min(ms_since(*this->error_at_ms_, now), kDefaultControllerNoDataGraceMs);
    this->error_sum_ += reading_error * static_cast<float>(dt) / 1000.0f;
    this->error_ms_ += dt;
  }
  this->error_at_ms_ = now;

  if (this->far_ == 0 && std::fabs(error) > kCycleFarBands) {
    this->far_ = error > 0.0f ? 1 : -1;
  } else if (this->far_ != 0 && error * static_cast<float>(this->far_) <= kCycleNearBands) {
    this->far_ = 0;
    this->cycle_running_ = false;
  }

  if (this->far_ != 0) {
    if (this->error_ms_ >= cycle) this->update_duty_();
    for (CycleUnit &unit : this->units_) this->switch_unit_(unit, this->far_ > 0, now);
    step.duty = this->far_ > 0 ? 1.0f : 0.0f;
  } else {
    if (!this->cycle_running_) {
      // Empieza (o retoma) con el duty que traía. Lo prendido sigue y es la tanda de este ciclo; lo apagado arranca ya
      // si falta equipo, o hace primero la pausa si sobra.
      this->cycle_running_ = true;
      this->last_begin_ms_.reset();
      this->duty_ = this->integral_;
      for (CycleUnit &unit : this->units_) {
        unit.carry_ms = 0;
        const uint32_t run = this->plan_run_(unit);
        unit.anchor_ms = unit.on ? now : now - (error >= 0.0f ? cycle : run);
        unit.run_ms = unit.on ? run : 0;
      }
    }
    for (size_t i = 0; i < this->units_.size(); i++) {
      CycleUnit &unit = this->units_[i];
      // Entre los comienzos de dos equipos pasa al menos ciclo/N: con dos, quedan desfasados medio ciclo.
      if (ms_since(unit.anchor_ms, now) >= cycle && (unit.on || this->can_start_(unit, now)) &&
          (!this->last_begin_ms_ || ms_since(*this->last_begin_ms_, now) >= cycle / this->units_.size())) {
        // El duty se calcula una vez por ciclo, con el primero; tras retomar por la pausa, sólo si juntó casi un ciclo.
        if (i == 0 && this->error_ms_ >= cycle / 4U * 3U) this->update_duty_();
        unit.anchor_ms = now;
        this->last_begin_ms_ = now;
        unit.run_ms = this->plan_run_(unit);
      }
      this->switch_unit_(unit, unit.run_ms >= cycle || ms_since(unit.anchor_ms, now) < unit.run_ms, now);
    }
    step.duty = this->duty_;
    const uint32_t elapsed = ms_since(this->units_.front().anchor_ms, now);
    step.cycle_left_ms = elapsed < cycle ? cycle - elapsed : 0;
  }

  bool any_on = false;
  for (size_t i = 0; i < this->config_.outputs.size(); i++) this->on_[i] = false;
  for (const CycleUnit &unit : this->units_) {
    for (size_t i = 0; i < this->config_.outputs.size(); i++)
      if (this->config_.outputs[i].role == unit.role) this->on_[i] = this->on_[i] || unit.on;
    any_on = any_on || unit.on;
    step.demands.push_back(OutputDemand{unit.role, unit.on, unit.key});
  }
  return any_on;
}

ControllerStep Controller::step(const ControllerContext &ctx) {
  this->roll_day_(ctx);
  this->roll_slot_(ctx);
  ControllerStep step;
  const bool co2 = this->config_.variable == Variable::CO2;

  if (!this->config_.enabled) {
    step.why = ControllerWhy::DISABLED;
    this->all_off_(step, ctx.now_ms);
    return step;
  }
  // VPD sin recorte a 0 para el conteo de hoja mojada: no depende del objetivo ni de la banda.
  if (this->config_.variable == Variable::VPD && ctx.signals != nullptr) {
    float raw = NAN;
    if (source_value(*ctx.signals, this->config_.source, Variable::VPD, ctx.now_ms, raw, ctx.leaf_offset_c, true))
      step.raw_value = raw;
  }
  if (co2 && ctx.light != LightState::ON && !this->config_.co2_night) {
    step.why = ControllerWhy::CO2_LIGHTS_OFF;
    this->all_off_(step, ctx.now_ms);
    return step;
  }
  if (co2 && ctx.exhaust_on) {
    step.why = ControllerWhy::CO2_EXHAUST;
    this->all_off_(step, ctx.now_ms);
    return step;
  }
  ControllerWhy no_target_why = ControllerWhy::NO_TARGET;
  if (!this->target_for_(ctx, step.target, no_target_why)) {
    step.why = no_target_why;
    this->all_off_(step, ctx.now_ms);
    return step;
  }
  if (!(this->config_.band > 0.0f)) {
    step.why = ControllerWhy::BAD_BAND;
    this->all_off_(step, ctx.now_ms);
    return step;
  }
  if (ctx.signals == nullptr ||
      !source_value(*ctx.signals, this->config_.source, this->config_.variable, ctx.now_ms, step.value,
                    ctx.leaf_offset_c)) {
    step.why = ControllerWhy::NO_DATA;
    if (!this->missing_data_) {
      this->missing_data_ = true;
      this->no_data_since_ms_ = ctx.now_ms;
    }
    // Un corte breve no cambia las salidas, tampoco al arrancar sin lectura. El CO2 no espera: sin dato, la válvula
    // cierra en el acto.
    const bool grace = ms_since(this->no_data_since_ms_, ctx.now_ms) < this->no_data_grace_ms_;
    if (!co2 && grace)
      return step;
    step.no_data = true;
    step.first_wait = grace && !this->had_data_;
    this->all_off_(step, ctx.now_ms);
    return step;
  }

  this->missing_data_ = false;
  this->had_data_ = true;
  step.active = true;
  // «En banda hoy» cuenta la lectura cruda (lo que vive la planta); el promedio sólo decide el mando.
  const float crudo = step.value;
  step.reading = crudo;
  if (this->config_.avg_ms > 0) step.value = this->average_(step.value, ctx.now_ms);
  const float v = step.value;
  const float target = step.target;
  const float half_band = this->config_.band / 2.0f;
  const float lower = target - half_band;
  const float upper = target + half_band;
  // Usar los mismos bordes que el control incluye ambos extremos aun con redondeo de float.
  const bool in_band = v >= lower && v <= upper;
  this->count_minute_(ctx, crudo >= lower && crudo <= upper);
  // Sin nada que lo empuje: en banda o fuera. Un ambiente sin salidas sólo vigila: siempre termina acá.
  const ControllerWhy idle = in_band ? ControllerWhy::IN_BAND : ControllerWhy::OUT_OF_BAND;

  if (co2 && this->config_.pulse_ms > 0) {
    const uint32_t elapsed = ms_since(this->co2_stage_since_ms_, ctx.now_ms);
    bool open = false;
    switch (this->co2_stage_) {
      case Co2Stage::IDLE:
        if (v <= lower) {
          this->co2_stage_ = Co2Stage::PULSE;
          this->co2_stage_since_ms_ = ctx.now_ms;
          this->co2_pulse_len_ms_ = co2_pulse_ms(this->config_, v, target);
          open = true;
        }
        break;
      case Co2Stage::PULSE:
        if (elapsed >= this->co2_pulse_len_ms_) {
          this->co2_stage_ = Co2Stage::WAIT;
          this->co2_stage_since_ms_ = ctx.now_ms;
        } else {
          open = true;
        }
        break;
      case Co2Stage::WAIT:
        if (elapsed >= this->config_.wait_ms) {
          if (v < target) {
            this->co2_stage_ = Co2Stage::PULSE;
            this->co2_stage_since_ms_ = ctx.now_ms;
            this->co2_pulse_len_ms_ = co2_pulse_ms(this->config_, v, target);
            open = true;
          } else {
            this->co2_stage_ = Co2Stage::IDLE;
          }
        }
        break;
    }
    step.why = open ? ControllerWhy::DEMAND
                    : (this->co2_stage_ == Co2Stage::WAIT ? ControllerWhy::CO2_WAIT : idle);
    for (size_t i = 0; i < this->config_.outputs.size(); i++) {
      this->on_[i] = open && this->config_.outputs[i].direction == Direction::RAISES;
      step.demands.push_back(OutputDemand{this->config_.outputs[i].role, this->on_[i]});
    }
    return step;
  }

  if (this->cycling_()) {
    const float sign = this->config_.outputs.front().direction == Direction::LOWERS ? 1.0f : -1.0f;
    const bool on = this->step_cycle_(ctx, sign * (v - target) / this->config_.band,
                                      sign * (crudo - target) / this->config_.band, step);
    step.why = on ? ControllerWhy::DEMAND : idle;
    return step;
  }

  bool any_on = false;
  for (size_t i = 0; i < this->config_.outputs.size(); i++) {
    const bool lowers = this->config_.outputs[i].direction == Direction::LOWERS;
    bool on = this->on_[i];
    if (lowers) {
      if (!on && v >= upper)
        on = true;
      else if (on && v <= lower)
        on = false;
    } else {
      if (!on && v <= lower)
        on = true;
      else if (on && v >= upper)
        on = false;
    }
    this->on_[i] = on;
    any_on = any_on || on;
    step.demands.push_back(OutputDemand{this->config_.outputs[i].role, on});
  }
  step.why = any_on ? ControllerWhy::DEMAND : idle;
  return step;
}

namespace {

// Sólo prende por histéresis un controlador habilitado y con banda > 0 (si no, step apaga todo). CO2 queda afuera:
// va por pulso y espera, y esa rama sólo prende la salida RAISES (la válvula); la LOWERS nunca prende.
bool puede_prender_(const ControllerConfig &c) {
  return c.enabled && c.band > 0.0f && c.variable != Variable::CO2;
}

bool tiene_salida_(const ControllerConfig &c, Direction d) {
  for (const ControllerOutput &o : c.outputs)
    if (o.direction == d) return true;
  return false;
}

std::string etiqueta_(const ControllerConfig &c) { return c.name.empty() ? c.id : c.name; }

// Quien sube (RAISES, t_sube, b_sube) y quien baja (LOWERS, t_baja, b_baja) prenden a la vez si, bajando, quien sube
// arranca en t_sube - b_sube/2 y quien baja sigue prendido mientras v > t_baja - b_baja/2; o, subiendo, quien baja
// arranca en t_baja + b_baja/2 y quien sube sigue prendido mientras v < t_sube + b_sube/2.
// Son las mismas comparaciones que Controller::step; bordes iguales apagan uno al prender el otro.
bool se_pisan_(float t_sube, float b_sube, float t_baja, float b_baja) {
  return t_baja - b_baja / 2.0f < t_sube - b_sube / 2.0f ||
         t_baja + b_baja / 2.0f < t_sube + b_sube / 2.0f;
}

bool se_pisan_en_franja_(const Controller &sube, const Controller &baja, const Phase &phase, bool day) {
  const auto clash_at = [&](int32_t ramp_day) {
    float t_sube = NAN, t_baja = NAN;
    return sube.target_in(phase, day, t_sube, ramp_day) && baja.target_in(phase, day, t_baja, ramp_day) &&
           se_pisan_(t_sube, sube.config().band, t_baja, baja.config().band);
  };
  if (clash_at(-1) || clash_at(std::numeric_limits<int32_t>::max())) return true;
  if (phase.duration_days == 0) return false;
  // Ambos heredan la misma curva, o uno compara contra un objetivo fijo. Los segmentos
  // son monótonos y el redondeo puede salir del rango junto a un extremo sin redondear.
  if (clash_at(0) || clash_at(1) || clash_at(phase.duration_days - 2)) return true;
  const auto &ramp = day ? phase.day_ramp : phase.night_ramp;
  for (const auto *value : {&ramp.temp, &ramp.humidity}) {
    if (!value->anchor) continue;
    const int32_t anchor_day = value->anchor->day;
    if (clash_at(anchor_day - 1) || clash_at(anchor_day) || clash_at(anchor_day + 1)) return true;
  }
  return false;
}

// Mensaje del primer par que se pisa en alguna fase (de día o de noche); vacío si ninguno.
std::string pisan_(const Controller &sube, const Controller &baja, const std::vector<Phase> &phases) {
  for (const Phase &phase : phases) {
    std::string periodos;
    for (const bool day : {true, false}) {
      if (!se_pisan_en_franja_(sube, baja, phase, day)) continue;
      if (!periodos.empty()) periodos += " y ";
      periodos += day ? "de día" : "de noche";
    }
    if (!periodos.empty())
      return "controladores que se pisan: \"" + etiqueta_(sube.config()) + "\" sube " +
             variable_phrase(sube.config().variable) + " y \"" + etiqueta_(baja.config()) +
             "\" la baja. En la fase \"" + phase.name + "\" (" + periodos +
             ") los dos quedan prendidos a la vez. Ajustar los objetivos o las bandas.";
  }
  return "";
}

}  // namespace

const char *variable_phrase(Variable variable) {
  switch (variable) {
    case Variable::TEMP:
      return "la temperatura";
    case Variable::RH:
      return "la humedad";
    case Variable::VPD:
      return "el VPD";
    case Variable::CO2:
      return "el CO2";
    default:
      return "la variable";
  }
}

RoleEffect role_effect(const std::string &role, Variable variable) {
  // Cada rol se ofrece para lo que es su trabajo; sus efectos de costado (el calor del deshumidificador, la HR que baja
  // con el calefactor) no se ofrecen como palanca.
  const bool temp = variable == Variable::TEMP, rh = variable == Variable::RH, vpd = variable == Variable::VPD;
  // Deshumidificador: saca agua, la HR baja; el VPD sube (y más todavía con el calor de su compresor).
  if (role == "deshumidificador") return rh ? RoleEffect::LOWERS : vpd ? RoleEffect::RAISES : RoleEffect::NONE;
  // Humidificador: agrega agua, la HR sube y el VPD baja.
  if (role == "humidificador") return rh ? RoleEffect::RAISES : vpd ? RoleEffect::LOWERS : RoleEffect::NONE;
  if (role == "calefactor") return temp ? RoleEffect::RAISES : RoleEffect::NONE;
  // Aire por IR: en T el sentido es el modo (frío o calor). En HR y VPD depende de cuánto condense: no se ofrece.
  if (role == "aire") return temp ? RoleEffect::CHOOSE : RoleEffect::NONE;
  // Extractor: lleva la sala hacia el aire de afuera, que el master no conoce. En CO2 no es salida: es el corte fijo
  // de la inyección (kExhaustRole), y la rama de pulsos nunca prende una salida que baja.
  if (role == kExhaustRole) return temp || rh || vpd ? RoleEffect::CHOOSE : RoleEffect::NONE;
  if (role == "co2_valvula" || role == "co2") return variable == Variable::CO2 ? RoleEffect::RAISES : RoleEffect::NONE;
  // Luz, ventilador (mezcla, no cambia el promedio), riego y Otro: no son salidas de un ambiente.
  if (role == "otro" || role == "luz" || role == "luz_sensor" || role == "ventilador" || role == "bomba" || role == "flujo" ||
      role.rfind("zona", 0) == 0)
    return RoleEffect::NONE;
  // Un rol que el master no conoce (puesto por API): su efecto lo dice el usuario.
  return variable == Variable::LUX ? RoleEffect::NONE : RoleEffect::CHOOSE;
}

const std::vector<std::string> &controller_roles() {
  // Sin "aire": lo maneja la página Aire. role_effect lo sigue conociendo para cargar un ambiente guardado antes.
  static const std::vector<std::string> roles{"deshumidificador", "humidificador", "calefactor", kExhaustRole,
                                              "co2_valvula"};
  return roles;
}

std::string controllers_clash(const std::vector<ControllerConfig> &controllers, const std::vector<Phase> &phases) {
  std::vector<Controller> ctl;
  for (const ControllerConfig &c : controllers)
    if (puede_prender_(c)) ctl.emplace_back(c);
  for (size_t i = 0; i < ctl.size(); i++)
    for (size_t j = 0; j < ctl.size(); j++) {
      const ControllerConfig &sube = ctl[i].config();
      const ControllerConfig &baja = ctl[j].config();
      if (i == j || sube.variable != baja.variable || !tiene_salida_(sube, Direction::RAISES) ||
          !tiene_salida_(baja, Direction::LOWERS))
        continue;
      const std::string aviso = pisan_(ctl[i], ctl[j], phases);
      if (!aviso.empty()) return aviso;
    }
  return "";
}

}  // namespace cp
