#include "rules.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "tod.h"

namespace cp {

namespace {

// Un salto de hora más grande que esto (sincronización, cambio manual) no dispara reglas.
constexpr int32_t kMaxClockJumpS = 900;

bool compare(float v, Compare c, float threshold) { return c == Compare::ABOVE ? v > threshold : v < threshold; }

bool signal_value(const std::string &key, const RuleContext &ctx, float &out) {
  if (ctx.signals == nullptr) return false;
  // El VPD publicado sigue siendo de aire. Al decidir, usar el mismo offset que el controlador,
  // también para virtuales; sin offset se conserva la lectura publicada de siempre.
  if (ctx.leaf_offset_c != 0.0f && key.size() > 4 && key.compare(key.size() - 4, 4, "/vpd") == 0)
    return ctx.signals->point_value(key.substr(0, key.size() - 4), Variable::VPD, ctx.now_ms, out, ctx.leaf_offset_c);
  return ctx.signals->get(key, ctx.now_ms, out);
}

}  // namespace

bool rule_setting_allowed(const std::string &entity) {
  return std::any_of(std::begin(kRuleSettings), std::end(kRuleSettings),
                     [&](const RuleSetting &s) { return entity == s.entity; });
}

bool rule_setting_allowed(const std::string &entity, const std::string &output_entity) {
  return std::any_of(std::begin(kRuleSettings), std::end(kRuleSettings),
                     [&](const RuleSetting &s) { return entity == s.entity && output_entity == s.output; });
}

bool asks_setting(const Rule &rule, const std::string &output, const std::string &entity, const std::string &value) {
  return std::any_of(rule.actions.begin(), rule.actions.end(), [&](const Action &a) {
    return a.kind == ActionKind::SET_SETTING && a.output == output && a.entity == entity && a.value == value;
  });
}

bool same_trigger(const Trigger &a, const Trigger &b) {
  const bool same_value = (std::isnan(a.value) && std::isnan(b.value)) || a.value == b.value;
  return a.kind == b.kind && a.minute_of_day == b.minute_of_day && a.light_on == b.light_on &&
         a.offset_min == b.offset_min && a.key == b.key && a.compare == b.compare && same_value &&
         a.sustain_ms == b.sustain_ms && a.sustain_ramp == b.sustain_ramp && a.hysteresis_pct == b.hysteresis_pct &&
         a.output == b.output && a.state_on == b.state_on && a.every_ms == b.every_ms;
}

uint32_t ramp_sustain_ms(uint32_t ramp_s) {
  const uint32_t minutes = (ramp_s + 59U) / 60U + 1U;
  return (minutes < 2U ? 2U : minutes) * 60000U;
}

void RulesEngine::set_rules(std::vector<Rule> rules, const std::set<std::string> &disarmed) {
  for (auto it = this->switched_.begin(); it != this->switched_.end();) {
    if (disarmed.count(it->first) != 0) { ++it; continue; }  // vuelve cuando se repare
    const auto rule = std::find_if(rules.begin(), rules.end(), [&](const Rule &r) { return r.id == it->first; });
    if (rule == rules.end() || rule->review || rule->enabled != it->second.configured) {
      it = this->switched_.erase(it);
      continue;
    }
    rule->enabled = it->second.enabled;
    ++it;
  }
  std::vector<TriggerState> states(rules.size());
  for (size_t i = 0; i < rules.size(); i++) {
    for (size_t j = 0; j < this->rules_.size(); j++) {
      // La marca del último día sólo pasa si el "Cuando" no cambió: una hora nueva que todavía no pasó puede disparar hoy.
      if (this->rules_[j].id == rules[i].id && same_trigger(this->rules_[j].trigger, rules[i].trigger))
        states[i].last_fired_day = this->states_[j].last_fired_day;
      if (this->rules_[j].id == rules[i].id && same_trigger(this->rules_[j].trigger, rules[i].trigger) &&
          this->rules_[j].enabled == rules[i].enabled)
        states[i] = this->states_[j];
    }
  }
  this->rules_ = std::move(rules);
  this->states_ = std::move(states);
}

bool RulesEngine::set_enabled(const std::string &id, bool enabled) {
  for (size_t i = 0; i < this->rules_.size(); i++) {
    if (this->rules_[i].id == id) {
      if (enabled && this->rules_[i].review) return false;
      const auto it = this->switched_.find(id);
      const bool configured = it != this->switched_.end() ? it->second.configured : this->rules_[i].enabled;
      if (enabled == configured) this->switched_.erase(id);
      else this->switched_[id] = Switched{configured, enabled};
      this->rearm_(i, enabled);
      return true;
    }
  }
  return false;
}

void RulesEngine::rearm_(size_t i, bool enabled) {
  if (this->rules_[i].enabled != enabled) {
    const int32_t last_day = this->states_[i].last_fired_day;
    this->states_[i] = TriggerState{};  // se rearma desde cero
    this->states_[i].last_fired_day = last_day;
  }
  this->rules_[i].enabled = enabled;
}

void RulesEngine::release_enabled(const std::string &id) {
  const auto it = this->switched_.find(id);
  if (it == this->switched_.end()) return;
  for (size_t i = 0; i < this->rules_.size(); i++)
    if (this->rules_[i].id == id && this->rules_[i].enabled == it->second.enabled) this->rearm_(i, it->second.configured);
  this->switched_.erase(it);
}

std::map<std::string, bool> RulesEngine::switched() const {
  std::map<std::string, bool> out;
  for (const auto &kv : this->switched_) out[kv.first] = kv.second.enabled;
  return out;
}

std::vector<RulesEngine::FiredDay> RulesEngine::fired_days() const {
  std::vector<FiredDay> marks;
  for (size_t i = 0; i < this->rules_.size(); i++) {
    const Rule &rule = this->rules_[i];
    if (rule.trigger.kind == TriggerKind::TIME_OF_DAY && this->states_[i].last_fired_day != INT32_MIN)
      marks.push_back(FiredDay{rule.id, rule.trigger.minute_of_day, this->states_[i].last_fired_day});
  }
  return marks;
}

void RulesEngine::restore_fired_days(const std::vector<FiredDay> &marks) {
  for (const FiredDay &mark : marks) {
    for (size_t i = 0; i < this->rules_.size(); i++) {
      const Rule &rule = this->rules_[i];
      if (rule.id == mark.rule && rule.trigger.kind == TriggerKind::TIME_OF_DAY &&
          rule.trigger.minute_of_day == mark.minute_of_day)
        this->states_[i].last_fired_day = mark.day;
    }
  }
}

const Rule *RulesEngine::find(const std::string &id) const {
  for (const Rule &rule : this->rules_) {
    if (rule.id == id)
      return &rule;
  }
  return nullptr;
}

std::vector<size_t> RulesEngine::evaluate(const RuleContext &ctx) {
  std::vector<size_t> fired;
  for (size_t i = 0; i < this->rules_.size(); i++) {
    const Rule &rule = this->rules_[i];
    TriggerState &st = this->states_[i];
    if (!rule.enabled)
      continue;
    const bool hit = this->triggered_(rule, st, ctx);
    if (rule.trigger.kind != TriggerKind::SENSOR)
      st.primed = true;
    if (hit && this->conditions_hold_(rule, ctx)) {
      if (rule.trigger.kind == TriggerKind::TIME_OF_DAY ||
          (rule.trigger.kind == TriggerKind::LIGHT && ctx.light != nullptr &&
           ctx.light->mode() == LightMode::SCHEDULE && !ctx.light->waiting_for_time(ctx.wall)))
        st.last_fired_day = ctx.wall.day;
      fired.push_back(i);
    }
  }
  return fired;
}

bool RulesEngine::triggered_(const Rule &rule, TriggerState &st, const RuleContext &ctx) {
  const Trigger &t = rule.trigger;
  switch (t.kind) {
    case TriggerKind::TIME_OF_DAY: {
      if (!ctx.wall.valid) {
        st.prev_wall_valid = false;
        return false;
      }
      bool fire = false;
      bool late = false;  // arranque sin hora: el objetivo de hoy pasó antes de la primera hora válida
      const int64_t now_wall = static_cast<int64_t>(ctx.wall.day) * kSecondsPerDay + ctx.wall.sec_of_day;
      const int64_t target = static_cast<int64_t>(ctx.wall.day) * kSecondsPerDay + tod_wrap(t.minute_of_day) * 60;
      if (st.prev_wall_valid) {
        const int64_t delta = now_wall - st.prev_wall_s;
        fire = delta > 0 && delta <= kMaxClockJumpS && st.prev_wall_s < target && target <= now_wall &&
               ctx.wall.day > st.last_fired_day;
      } else if (st.primed && !st.had_valid) {
        // La hora llega tarde (arranque sin hora, p. ej. sin internet): si el objetivo de hoy ya pasó y no se
        // disparó, se dispara igual. Un corte de hora después de haber tenido hora válida no cuenta: no repite.
        late = target <= now_wall && ctx.wall.day > st.last_fired_day;
        fire = late;
      }
      st.had_valid = true;
      st.prev_wall_s = now_wall;
      st.prev_sec_of_day = ctx.wall.sec_of_day;
      st.prev_wall_valid = true;
      return fire;
    }

    case TriggerKind::LIGHT: {
      if (ctx.light == nullptr)
        return false;
      if (ctx.light->waiting_for_time(ctx.wall)) {
        // El corte de la franja puede disparar por tiempo transcurrido, pero no hay un próximo encendido.
        st.prev_wall_valid = false;
        if (t.light_on) return false;
      } else if (ctx.light->mode() == LightMode::SCHEDULE) {
        const int64_t now_wall = static_cast<int64_t>(ctx.wall.day) * kSecondsPerDay + ctx.wall.sec_of_day;
        const int64_t previous_wall = st.prev_wall_s;
        const int64_t delta = now_wall - previous_wall;
        const bool normal = ctx.wall.valid && st.prev_wall_valid && delta > 0 && delta <= kMaxClockJumpS;
        st.prev_wall_s = now_wall;
        st.prev_wall_valid = ctx.wall.valid;
        if (!normal || ctx.wall.day <= st.last_fired_day) {
          st.prev_light_s = -1;
          return false;
        }
        if (ctx.light->schedule().minutes_on == kMinutesPerDay) {
          // Luz continua: referencia diaria de la fase, no un evento de encendido fisico.
          st.prev_light_s = -1;
          if (!t.light_on)
            return false;
          const int32_t minute = tod_wrap(ctx.light->schedule().on_minute + t.offset_min);
          const int64_t target = static_cast<int64_t>(ctx.wall.day) * kSecondsPerDay + minute * 60;
          return previous_wall < target && target <= now_wall;
        }
      }
      if (t.offset_min == 0)
        return ctx.light_event == (t.light_on ? LightEvent::TURNED_ON : LightEvent::TURNED_OFF);
      const int32_t n = (t.offset_min < 0 ? -t.offset_min : t.offset_min) * 60;
      bool fire = false;
      if (t.offset_min < 0) {
        // "N min antes": los segundos que faltan bajan hasta cruzar N.
        const int32_t until = t.light_on ? ctx.light->seconds_until_on(ctx.wall, ctx.now_ms)
                                         : ctx.light->seconds_until_off(ctx.wall, ctx.now_ms);
        fire = st.primed && st.prev_light_s > n && until >= 0 && until <= n && st.prev_light_s - until <= kMaxClockJumpS;
        st.prev_light_s = until;
      } else {
        // "N min después": los segundos desde el evento suben hasta cruzar N.
        const int32_t since = t.light_on ? ctx.light->seconds_since_on(ctx.wall, ctx.now_ms)
                                         : ctx.light->seconds_since_off(ctx.wall, ctx.now_ms);
        fire = st.primed && st.prev_light_s >= 0 && st.prev_light_s < n && since >= n &&
               since - st.prev_light_s <= kMaxClockJumpS;
        st.prev_light_s = since;
      }
      return fire;
    }

    case TriggerKind::SENSOR: {
      float v = 0.0f;
      const bool valid = signal_value(t.key, ctx, v);
      const bool cond = valid && compare(v, t.compare, t.value);
      // El sostenido de rampa se calcula en cada tick: cambiar la rampa del nodo cambia la regla sin editarla.
      const uint32_t sustain_ms = t.sustain_ramp ? ramp_sustain_ms(ctx.light_ramp_s) : t.sustain_ms;
      if (!st.primed) {
        if (!valid)
          return false;
        st.primed = true;
        // Línea de base: si ya está del otro lado del umbral al arrancar, no es un cruce.
        st.sensor_true = cond;
        // Un sostenido puede empezar en la primera muestra válida; una regla
        // instantánea necesita un cruce posterior para disparar.
        st.sensor_fired = cond && sustain_ms == 0;
        st.sensor_since_ms = ctx.now_ms;
        return false;
      }
      if (!cond) {
        st.sensor_true = false;
        const double band = std::fabs(static_cast<double>(t.value)) * t.hysteresis_pct / 100.0;
        const bool rearm = valid && (t.compare == Compare::BELOW ? v > t.value + band : v < t.value - band);
        if (rearm)
          st.sensor_fired = false;
        return false;
      }
      if (!st.sensor_true) {
        st.sensor_true = true;
        st.sensor_since_ms = ctx.now_ms;
      }
      if (!st.sensor_fired && ms_since(st.sensor_since_ms, ctx.now_ms) >= sustain_ms) {
        st.sensor_fired = true;
        return true;
      }
      return false;
    }

    case TriggerKind::DEVICE: {
      const auto it = ctx.devices != nullptr ? ctx.devices->find(t.output) : std::map<std::string, bool>::const_iterator{};
      if (ctx.devices == nullptr || it == ctx.devices->end()) {
        st.prev_device_known = false;
        return false;
      }
      const bool fire = st.prev_device_known && st.prev_device_on != it->second && it->second == t.state_on;
      st.prev_device_known = true;
      st.prev_device_on = it->second;
      return fire;
    }

    case TriggerKind::INTERVAL: {
      if (t.every_ms == 0)
        return false;
      if (!st.primed) {
        st.interval_last_ms = ctx.now_ms;
        return false;
      }
      if (ms_since(st.interval_last_ms, ctx.now_ms) >= t.every_ms) {
        st.interval_last_ms = ctx.now_ms;
        return true;
      }
      return false;
    }
  }
  return false;
}

bool RulesEngine::conditions_hold_(const Rule &rule, const RuleContext &ctx) const {
  for (const Condition &c : rule.conditions) {
    switch (c.kind) {
      case ConditionKind::LIGHTS:
        if (ctx.light == nullptr || ctx.light->state() != (c.on ? LightState::ON : LightState::OFF))
          return false;
        break;
      case ConditionKind::PHASE:
        if (ctx.phase == nullptr || *ctx.phase != c.phase)
          return false;
        break;
      case ConditionKind::TIME_BETWEEN: {
        if (!ctx.wall.valid)
          return false;
        const int32_t m = ctx.wall.sec_of_day / 60;
        const int32_t from = tod_wrap(c.from_min);
        const int32_t to = tod_wrap(c.to_min);
        const bool inside = from == to ? c.all_day : !c.all_day &&
            (from < to ? (m >= from && m < to) : (m >= from || m < to));
        if (!inside)
          return false;
        break;
      }
      case ConditionKind::SENSOR: {
        float v = 0.0f;
        if (!signal_value(c.key, ctx, v) || !compare(v, c.compare, c.value))
          return false;
        break;
      }
      case ConditionKind::DAY: {
        // Día 0 = sin ciclo registrado o sin fecha de inicio: la condición no se cumple.
        const int32_t day = c.day_of == DaySource::CYCLE ? ctx.cycle_day : ctx.phase_day;
        if (day < 1 || (c.day_from != 0 && day < c.day_from) || (c.day_to != 0 && day > c.day_to))
          return false;
        break;
      }
      case ConditionKind::DEVICE: {
        if (ctx.devices == nullptr)
          return false;
        const auto it = ctx.devices->find(c.output);
        if (it == ctx.devices->end() || it->second != c.on)
          return false;
        break;
      }
    }
  }
  return true;
}

}  // namespace cp
