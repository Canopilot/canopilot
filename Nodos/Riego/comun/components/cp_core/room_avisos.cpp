#include "room.h"
#include "room_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace cp {

using namespace room_detail;

// Hoja mojada del día: cambia de día con el reloj de pared, igual que los controladores. Sin hora válida no cambia.
void Room::roll_leaf_wet_(const WallTime &wall) {
  if (!wall.valid || wall.day == this->leaf_wet_day_)
    return;
  this->leaf_wet_min_ = 0;
  this->leaf_wet_day_ = wall.day;
  this->leaf_wet_minute_ = -1;
}

// Un minuto con dato suma una vez (primer tick con dato del minuto). Cuenta si la hoja está mojada: VPD de hoja <= 0.
void Room::count_leaf_wet_(const WallTime &wall, float raw_vpd) {
  if (!wall.valid || !std::isfinite(raw_vpd))
    return;
  const int32_t minute = wall.sec_of_day / 60;
  if (minute == this->leaf_wet_minute_)
    return;
  this->leaf_wet_minute_ = minute;
  if (raw_vpd <= 0.0f)
    this->leaf_wet_min_++;
}

void Room::check_readings_(const WallTime &wall, uint32_t now_ms) {
  for (auto &entry : this->sensors_) {
    auto &watch = entry.second;
    if (watch.binary) {
      // Un binario publica sólo al cambiar: callado en ON u OFF es normal. Sólo un unknown sostenido es falla.
      if (watch.unknown && ms_since(watch.unknown_since_ms, now_ms) >= this->sensor_no_reading_ms_) watch.overdue = true;
    } else if (ms_since(watch.since_ms, now_ms) >= this->sensor_no_reading_ms_) {
      watch.overdue = true;
    }
    const std::string key = "sin-lectura:" + entry.first;
    // Equipo callado, con avisos pausados o actualizándose: sus sensores no sacan «sin lectura».
    const bool quiet = this->alerts_.device_silent(watch.source.device, now_ms) || this->alerts_.paused(watch.source.device) ||
                       this->alerts_.updating(watch.source.device);
    if (!watch.overdue || quiet) {
      this->alerts_.clear(key, now_ms);
      continue;
    }
    // "clima1 · Temperatura": el nombre de la entidad solo no dice de qué equipo es. Si se llaman igual («CO₂ · CO2»),
    // va uno solo.
    const std::string device_name = this->alerts_.display_device_name(watch.source.device);
    const std::string name = watch.source.name.empty() ? entry.first
                             : same_label(device_name, watch.source.name) ? device_name
                                                                         : device_name + " · " + watch.source.name;
    const uint32_t since = watch.binary ? watch.unknown_since_ms : watch.since_ms;
    const std::string text = name + " sin lectura hace " + std::to_string(ms_since(since, now_ms) / 60000U) + " min";
    const bool newly_active = this->alerts_.active().count(key) == 0;
    const bool sent = this->alerts_.raise(key, text, now_ms, "", watch.source.device, name + " volvió a dar lectura");
    if (newly_active || sent) this->log_(LogKind::EVENT, key, text, key, wall, now_ms);
  }
}

std::string Room::point_name(const std::string &point, const std::string &key) const {
  const auto label = this->point_labels_.find(point);
  if (label != this->point_labels_.end()) return label->second;
  const auto named = this->point_names_.find(point);
  if (named != this->point_names_.end() && !named->second.empty()) return named->second;
  const auto sensor = this->sensors_.find(key);
  return sensor == this->sensors_.end() ? point : this->alerts_.display_device_name(sensor->second.source.device);
}

// Virtual FIRST con same_air: principal y respaldo miden el mismo aire (mismo tubo), así que una diferencia sostenida
// de T o de HR es error de uno de los dos. Avisa; no cambia cuál manda. Sin dato de alguno no se compara.
void Room::check_pairs_(const WallTime &wall, uint32_t now_ms) {
  const auto dec1 = [](float v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%.1f", static_cast<double>(v));
    std::string s = buf;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
  };
  const auto label = [this](const std::string &point) { return this->point_name(point); };
  std::map<std::string, uint32_t> next;
  const auto check = [&](const Source &source) {
    const std::string &a = source.points[0];
    for (size_t i = 1; i < source.points.size(); ++i) {
      const std::string &b = source.points[i];
      const std::string key = "discrepan:" + a + "|" + b;
      if (next.count(key)) continue;
      float ta = 0.0f, tb = 0.0f, ha = 0.0f, hb = 0.0f;
      const bool t_ok = this->signals_.point_value(a, Variable::TEMP, now_ms, ta) &&
                        this->signals_.point_value(b, Variable::TEMP, now_ms, tb);
      const bool h_ok = this->signals_.point_value(a, Variable::RH, now_ms, ha) &&
                        this->signals_.point_value(b, Variable::RH, now_ms, hb);
      const float dt = t_ok ? std::fabs(ta - tb) : 0.0f;
      const float dh = h_ok ? std::fabs(ha - hb) : 0.0f;
      if (dt <= this->pair_temp_c_ && dh <= this->pair_rh_pct_) continue;
      const auto prev = this->pair_since_.find(key);
      const uint32_t since = prev == this->pair_since_.end() ? now_ms : prev->second;
      next[key] = since;
      if (ms_since(since, now_ms) < this->pair_sustain_ms_ || this->alerts_.paused(device_of(a))) continue;
      const std::string text = label(a) + " y " + label(b) + " no coinciden: " + dec1(dt) + " °C y " + dec1(dh) + " % HR de diferencia";
      const bool newly_active = this->alerts_.active().count(key) == 0;
      const bool sent = this->alerts_.raise(key, text, now_ms);
      if (newly_active || sent) this->log_(LogKind::EVENT, key, text, key, wall, now_ms);
    }
  };
  for (const auto &v : this->config_.virtuals)
    if (v.same_air && v.source.op == SourceOp::FIRST) check(v.source);
  this->pair_since_ = std::move(next);
  std::vector<std::string> done;
  for (const auto &entry : this->alerts_.active())
    if (entry.first.rfind("discrepan:", 0) == 0 && !this->pair_since_.count(entry.first)) done.push_back(entry.first);
  for (const auto &key : done) this->alerts_.clear(key, now_ms);
}

// Sólo avisa: usa la fuente vigente y el objetivo de la franja, también cuando el CO2 no inyecta.
// Un dato vencido, un objetivo nuevo o volver al rango reinician la espera continua.
void Room::check_relative_(const WallTime &wall, uint32_t now_ms) {
  std::map<std::string, RelativeWatch> next;
  for (const auto &ctrl : this->controllers_) {
    const auto &cc = ctrl.config();
    const Variable variable = cc.variable;
    if (!cc.enabled || (variable != Variable::TEMP && variable != Variable::RH && variable != Variable::CO2)) continue;
    const float limit = variable == Variable::TEMP ? this->relative_temp_c_ :
                        variable == Variable::RH ? this->relative_rh_pct_ : static_cast<float>(this->relative_co2_ppm_);
    if (limit <= 0.0f) continue;
    float value = NAN, target = NAN;
    const bool day = (variable == Variable::CO2 ? this->effective_light_(now_ms) : this->light().state()) == LightState::ON;
    if (!ctrl.target_in(this->phases_.climate_phase(this->phases_.active(), this->config_.leaf_offset_c), day, target, this->ramp_day(this->phases_.active(), wall)) ||
        !std::isfinite(target) || !source_value(this->signals_, cc.source, variable, now_ms, value)) continue;
    const auto members = source_members(this->signals_, cc.source, variable, now_ms);
    bool paused = false;
    for (const auto &point : members) paused = paused || this->alerts_.paused(device_of(point));
    if (paused) continue;
    for (const bool high : {true, false}) {
      if (!high && variable == Variable::CO2) continue;
      const std::string key = "relativo:" + cc.id + (high ? ":alta" : ":baja");
      if ((high ? value - target : target - value) <= limit) {
        this->alerts_.recover(key, now_ms);
        continue;
      }
      const auto previous = this->relative_since_.find(key);
      const uint32_t since = previous == this->relative_since_.end() || previous->second.target != target
                               ? now_ms : previous->second.since_ms;
      if (previous == this->relative_since_.end() || previous->second.target != target)
        this->alerts_.clear(key, now_ms);
      next[key] = RelativeWatch{since, target};
      if (ms_since(since, now_ms) < this->relative_sustain_ms_) continue;
      const std::string where = this->controller_label_(cc);
      const char *title = variable == Variable::TEMP ? (high ? "Temperatura sobre el objetivo" : "Temperatura bajo el objetivo") :
                          variable == Variable::RH ? (high ? "Humedad sobre el objetivo" : "Aire seco respecto del objetivo") :
                          "CO2 sobre el objetivo";
      const std::string unit_key = variable_key(variable);
      const std::string text = std::string(title) + ": " + reading_text(unit_key, value) + " en " + where +
                               " (objetivo " + reading_text(unit_key, target) + ") durante " +
                               std::to_string(ms_since(since, now_ms) / 60000U) + " min";
      const bool active = this->alerts_.active().count(key) != 0;
      const bool sent = this->alerts_.raise(key, text, now_ms, "control\nambiente\n" + cc.id, "",
                                          "Desvío respecto del objetivo resuelto en " + where);
      if (!active || sent) this->log_(LogKind::EVENT, key, text, key, wall, now_ms);
    }
  }
  this->relative_since_ = std::move(next);
  std::vector<std::string> done;
  for (const auto &entry : this->alerts_.active())
    if (entry.first.rfind("relativo:", 0) == 0 && !this->relative_since_.count(entry.first)) done.push_back(entry.first);
  for (const auto &key : done) this->alerts_.clear(key, now_ms);
}

std::string Room::controller_label_(const ControllerConfig &cc) const {
  if (!cc.name.empty()) return cc.name;
  int same = 0, index = 0;
  for (const auto &ctrl : this->controllers_) {
    const auto &other = ctrl.config();
    if (!other.name.empty() || other.variable != cc.variable) continue;
    ++same;
    if (other.id == cc.id) index = same;
  }
  std::string label = variable_label(cc.variable);
  return same > 1 && index > 0 ? label + " " + std::to_string(index) : label;
}

// Temperatura absoluta: avisa con el peor sensor; vuelve con margen. Sin límite o dato se cierra sin mensaje.
void Room::temp_extremes_(uint32_t now_ms, float &hottest, std::string &hot_key, float &coldest,
                          std::string &cold_key) const {
  hottest = -INFINITY;
  coldest = INFINITY;
  this->signals_.for_each(now_ms, [&](const std::string &key, float value, uint32_t, bool fresh) {
    std::string point;
    Variable variable;
    if (!fresh || !split_signal_key(key, point, variable) || variable != Variable::TEMP) return;
    if (this->alerts_.paused(device_of(key))) return;
    if (value > hottest) { hottest = value; hot_key = key; }
    if (value < coldest) { coldest = value; cold_key = key; }
  });
}

void Room::check_temp_(const WallTime &wall, uint32_t now_ms) {
  float hottest, coldest;
  std::string hot_key, cold_key;
  this->temp_extremes_(now_ms, hottest, hot_key, coldest, cold_key);
  const auto check = [&](const char *alert, float limit, bool high, float value, const std::string &key,
                         TempSettle &settle) {
    if (limit <= 0.0f || key.empty()) {
      settle.on = false;
      this->alerts_.clear(alert, now_ms);
      return;
    }
    const bool active = this->alerts_.active().count(alert) != 0;
    const float edge = active ? (high ? limit - kTempAlertHysteresisC : limit + kTempAlertHysteresisC) : limit;
    if (high ? value <= edge : value >= edge) {
      if (!active) return;
      if (!settle.on) {
        settle.on = true;
        settle.since_ms = now_ms;
      }
      if (ms_since(settle.since_ms, now_ms) >= kTempAlertSettleMs) {
        settle.on = false;
        this->alerts_.recover(alert, now_ms);
        return;
      }
    } else {
      settle.on = false;
    }
    std::string point;
    Variable variable;
    split_signal_key(key, point, variable);
    const std::string where = this->point_name(point, key);
    const std::string text = std::string(high ? "Temperatura alta: " : "Temperatura baja: ") + reading_text(key, value) +
                             " en " + where + (high ? " (avisa desde " : " (avisa por debajo de ") +
                             reading_text("temp", limit) +
                             // Dentro del margen (activo pero ya del lado bueno del límite): dice hasta dónde sigue.
                             (active && (high ? value < limit : value > limit)
                                  ? ", se cierra tras " + std::to_string(kTempAlertSettleMs / 60000U) + " min " +
                                        (high ? "bajo " : "sobre ") + reading_text("temp", edge)
                                  : std::string()) +
                             ")";
    const bool sent = this->alerts_.raise(alert, text, now_ms, "senal\n" + key, "", "Temperatura normal de nuevo");
    if (!active || sent) this->log_(LogKind::EVENT, alert, text, alert, wall, now_ms);
  };
  check("temp-alta", this->temp_high_c_, true, hottest, hot_key, this->temp_high_settle_);
  check("temp-baja", this->temp_low_c_, false, coldest, cold_key, this->temp_low_settle_);
}

// Humedad alta absoluta: contra la lectura principal de HR (la fuente del primer ambiente de HR activo), sostenida
// el mismo tiempo que los desvíos (relative_sustain_min) y con margen de vuelta, como la temperatura. Sin límite,
// ambiente, dato vigente o con el equipo en pausa, se cierra sin mensaje.
bool Room::rh_alert_reading_(uint32_t now_ms, float &value, std::string &control_id) const {
  value = NAN;
  bool hay_lectura = false, hay_control = false;
  for (const auto &ctrl : this->controllers_) {
    const auto &cc = ctrl.config();
    if (!cc.enabled || cc.variable != Variable::RH) continue;
    hay_control = true;
    if (source_value(this->signals_, cc.source, Variable::RH, now_ms, value) && std::isfinite(value)) {
      control_id = cc.id;
      hay_lectura = true;
      for (const auto &point : source_members(this->signals_, cc.source, Variable::RH, now_ms))
        if (this->alerts_.paused(device_of(point))) hay_lectura = false;
    }
    break;
  }
  // Sin ambiente de humedad: la HR más alta de la sala (fresca, de un equipo no pausado). El aviso es absoluto.
  if (!hay_control) {
    float mayor = -INFINITY;
    this->signals_.for_each(now_ms, [&](const std::string &key, float v, uint32_t, bool fresh) {
      std::string point;
      Variable variable;
      if (!fresh || !std::isfinite(v) || !split_signal_key(key, point, variable) || variable != Variable::RH) return;
      if (this->alerts_.paused(device_of(key))) return;
      if (v > mayor) mayor = v;
    });
    if (std::isfinite(mayor)) { value = mayor; hay_lectura = true; }
  }
  return hay_lectura;
}

// Lámpara demasiado lejos de la copa: avisa mientras la distancia anotada pase del límite. Sin límite o sin medir, nada.
void Room::check_lamp_height_(uint32_t now_ms) {
  const char *alert = "altura-lampara";
  if (this->lamp_max_cm_ <= 0.0f || this->lamp_cm_ <= this->lamp_max_cm_) {
    this->alerts_.clear(alert, now_ms);
    return;
  }
  this->alerts_.raise(alert,
                      "La lámpara está a " + std::to_string(static_cast<long>(std::lround(this->lamp_cm_))) +
                          " cm de la copa (límite " + std::to_string(static_cast<long>(std::lround(this->lamp_max_cm_))) + " cm)",
                      now_ms);
}

void Room::check_rh_(const WallTime &wall, uint32_t now_ms) {
  const char *alert = "rh-alta";
  float value = NAN;
  std::string control_id;
  if (this->rh_high_pct_ <= 0.0f || !this->rh_alert_reading_(now_ms, value, control_id)) {
    this->rh_high_seen_ = false;
    this->alerts_.clear(alert, now_ms);
    return;
  }
  const float limit = this->rh_high_pct_;
  const bool active = this->alerts_.active().count(alert) != 0;
  if (value <= (active ? limit - kRhAlertHysteresisPct : limit)) {
    this->rh_high_seen_ = false;
    this->alerts_.recover(alert, now_ms, "Humedad normal de nuevo");
    return;
  }
  if (!this->rh_high_seen_) {
    this->rh_high_seen_ = true;
    this->rh_high_since_ms_ = now_ms;
  }
  if (ms_since(this->rh_high_since_ms_, now_ms) < this->relative_sustain_ms_) return;
  const std::string text = "Humedad alta: " + reading_text("rh", value) + " (límite " + reading_text("rh", limit) + ")";
  const bool sent = this->alerts_.raise(alert, text, now_ms, control_id.empty() ? "" : "control\nambiente\n" + control_id, "", "Humedad normal de nuevo");
  if (!active || sent) this->log_(LogKind::EVENT, alert, text, alert, wall, now_ms);
}

// Luz en la noche: sólo con las luces por horario y una fase con noche. Luz informada prendida (salida con rol luz) o
// lux por encima del «apaga» del modo sensor, sostenido sin cortes. No toca el control de la luz: sólo avisa.
// Sin dato fresco conserva el estado y pausa la cuenta. Se apagó o amaneció = «Volvió»;
// sin aviso configurado o sin horario, se cierra sin mensaje.
bool Room::light_night_enabled_(const WallTime &wall) const {
  return this->light_night_ms_ != 0 && light_night_blocker_(wall) == nullptr;
}

// Por qué «Luz en la noche», configurado, no se puede evaluar ahora: sin hora, luces que no van por horario o una fase
// sin noche. nullptr = se puede.
const char *Room::light_night_blocker_(const WallTime &wall) const {
  const auto &schedule = this->lighting_.light().schedule();
  if (!wall.valid) return "no_clock";
  if (this->config_.light_mode != LightMode::SCHEDULE) return "light_mode";
  if (schedule.minutes_on <= 0 || schedule.minutes_on >= 1440) return "no_night";
  return nullptr;
}

bool Room::light_night_scan_(uint32_t now_ms, std::string &seen, bool &relay, bool &unknown) const {
  bool fuente = false;
  const auto role = this->config_.roles.find(kLightRole);
  if (role != this->config_.roles.end())
    for (const auto &out : role->second) {
      bool on = false;
      if (this->alerts_.paused(this->output_device_(out))) continue;
      if (!this->observed_fresh_(out, now_ms, on)) {
        unknown = true;
        continue;
      }
      fuente = true;
      if (!on) continue;
      seen = this->alerts_.display_name(out);
      relay = true;
      break;
    }
  if (!seen.empty()) return fuente;
  const float off_lux = this->config_.light_thresholds.off_lux;
  this->signals_.for_each(now_ms, [&](const std::string &key, float value, uint32_t, bool fresh) {
    std::string point;
    Variable variable;
    if (!seen.empty() || !split_signal_key(key, point, variable) || variable != Variable::LUX) return;
    if (this->alerts_.paused(device_of(key))) return;
    if (!fresh) {
      unknown = true;
      return;
    }
    fuente = true;
    if (!(value > off_lux)) return;
    seen = this->point_name(point, key) + " marca " + reading_text(key, value);
  });
  return fuente;
}

void Room::check_light_night_(const WallTime &wall, uint32_t now_ms) {
  const char *alert = "luz-noche";
  const auto &schedule = this->lighting_.light().schedule();
  if (!this->light_night_enabled_(wall)) {
    this->light_night_seen_ = false;
    this->light_night_unknown_ = false;
    this->alerts_.clear(alert, now_ms);
    return;
  }
  std::string seen;
  bool unknown = false;
  bool relay = false;
  if (!schedule_is_on(schedule, wall.sec_of_day)) this->light_night_scan_(now_ms, seen, relay, unknown);
  if (seen.empty()) {
    if (unknown) {
      if (this->light_night_seen_ && !this->light_night_unknown_) {
        this->light_night_unknown_ = true;
        this->light_night_unknown_since_ms_ = now_ms;
      }
      return;
    }
    this->light_night_seen_ = false;
    this->light_night_unknown_ = false;
    this->alerts_.recover(alert, now_ms);
    return;
  }
  if (!this->light_night_seen_) {
    this->light_night_seen_ = true;
    this->light_night_since_ms_ = now_ms;
  }
  if (this->light_night_unknown_) {
    this->light_night_since_ms_ += ms_since(this->light_night_unknown_since_ms_, now_ms);
    this->light_night_unknown_ = false;
  }
  const uint32_t held = ms_since(this->light_night_since_ms_, now_ms);
  if (held < this->light_night_ms_) return;
  const bool active = this->alerts_.active().count(alert) != 0;
  // Una salida que informa prendida no es luz medida: el texto dice cuál de las dos se vio.
  const std::string text = std::string(relay ? "Salida de luz prendida en la noche hace " : "Luz detectada en la noche hace ") +
                           std::to_string(held / 60000U) + " min: " + seen;
  const bool sent = this->alerts_.raise(alert, text, now_ms, "", "", "Ya no hay luz en la noche");
  if (!active || sent) this->log_(LogKind::EVENT, alert, text, alert, wall, now_ms);
}

// «Lámpara caída»: con la orden a las luces sin cambios y en régimen (prendidas, fuera de rampa), si la luz medida baja N % o
// más contra su propia mediana normal en TODOS los sensores de luz por más de 10 min. Un sensor solo que baja es una planta
// o una visita, no la lámpara: por eso hacen falta al menos dos. Sin lectura o con un sensor mudo no se evalúa: nunca avisa por falta de dato.
constexpr uint32_t kLampDropHoldMs = 10U * 60000U;
constexpr uint32_t kLampSampleMs = 60000U;
constexpr size_t kLampNormalMax = 30;
constexpr size_t kLampNormalMin = 5;
constexpr size_t kLampMinSensors = 2;

size_t Room::lamp_sensors_(uint32_t now_ms, std::map<std::string, float> &out, bool &stale) const {
  this->signals_.for_each(now_ms, [&](const std::string &key, float value, uint32_t, bool fresh) {
    std::string point;
    Variable variable;
    if (!split_signal_key(key, point, variable) || variable != Variable::LUX) return;
    if (this->alerts_.paused(device_of(key))) return;
    if (!fresh || !std::isfinite(value)) {
      stale = true;
      return;
    }
    out[key] = value;
  });
  return out.size();
}

void Room::lamp_drop_reset_(uint32_t now_ms) {
  this->lamp_sensors_state_.clear();
  this->lamp_sampled_ = false;
  this->alerts_.clear("lampara-caida", now_ms);
}

void Room::check_lamp_drop_(uint32_t now_ms) {
  const char *alert = "lampara-caida";
  if (this->lamp_drop_pct_ == 0) {
    if (this->lamp_regime_ || !this->lamp_sensors_state_.empty()) this->lamp_drop_reset_(now_ms);
    this->lamp_regime_ = false;
    return;
  }
  // Régimen: luces prendidas, sin rampa ni preparación, y la orden a las luces igual que antes.
  std::string signature;
  const auto role = this->config_.roles.find(kLightRole);
  if (role != this->config_.roles.end())
    for (const auto &out : role->second) {
      const OutputReport c = this->effective_command(out);
      signature += out + (c.has_on ? (c.on ? "=1" : "=0") : "=?") + (c.has_level ? ":" + std::to_string(static_cast<int>(c.level + 0.5f)) : "") + ";";
    }
  const bool regime = !signature.empty() && this->light().state() == LightState::ON && !this->lighting_.dims_held();
  if (!regime || signature != this->lamp_signature_ || !this->lamp_regime_) {
    const bool changed = signature != this->lamp_signature_ || !regime || !this->lamp_regime_;
    this->lamp_signature_ = signature;
    this->lamp_regime_ = regime;
    this->lamp_regime_since_ms_ = now_ms;
    if (changed) this->lamp_drop_reset_(now_ms);
    return;
  }
  // La rampa de la luz regulable y un minuto de margen: antes la luz medida todavía sube o baja.
  const uint32_t ramp_s = this->lighting_.ramp_s() != 0 ? this->lighting_.ramp_s() : kLightRampDefaultS;
  if (ms_since(this->lamp_regime_since_ms_, now_ms) < ramp_s * 1000U + kLampSampleMs) return;
  if (this->lamp_sampled_ && ms_since(this->lamp_sample_ms_, now_ms) < kLampSampleMs) return;
  std::map<std::string, float> now;
  bool stale = false;
  this->lamp_sensors_(now_ms, now, stale);
  if (stale || now.size() < kLampMinSensors) return;  // con un sensor mudo o de menos no se evalúa
  this->lamp_sampled_ = true;
  this->lamp_sample_ms_ = now_ms;
  const float keep = 1.0f - static_cast<float>(this->lamp_drop_pct_) / 100.0f;
  bool all_below = true;
  uint32_t shortest = UINT32_MAX;
  for (const auto &kv : now) {
    auto &s = this->lamp_sensors_state_[kv.first];
    float median = NAN;
    if (s.normal.size() >= kLampNormalMin) {
      auto sorted = s.normal;
      std::sort(sorted.begin(), sorted.end());
      median = sorted[sorted.size() / 2];
    }
    if (std::isfinite(median) && median > 0.0f && kv.second < median * keep) {
      if (!s.below) {
        s.below = true;
        s.below_since_ms = now_ms;
      }
      shortest = std::min(shortest, ms_since(s.below_since_ms, now_ms));
    } else {
      // Lo normal alimenta la mediana; lo que baja no, así la referencia no se corre hacia la lámpara apagada.
      s.below = false;
      s.normal.push_back(kv.second);
      if (s.normal.size() > kLampNormalMax) s.normal.erase(s.normal.begin());
      all_below = false;
    }
  }
  if (!all_below) {
    this->alerts_.recover(alert, now_ms, "La luz medida volvió");
    return;
  }
  if (shortest < kLampDropHoldMs) return;
  const std::string text = "Lámpara caída: la luz medida bajó " + std::to_string(this->lamp_drop_pct_) + " % o más en todos los sensores hace " +
                           std::to_string(shortest / 60000U) + " min";
  this->alerts_.raise(alert, text, now_ms, "", "", "La luz medida volvió");
}

std::vector<Room::AlertWatch> Room::alert_watch(const WallTime &wall, uint32_t now_ms) const {
  std::vector<AlertWatch> out;
  float hottest, coldest, rh;
  std::string hot_key, cold_key, control_id;
  this->temp_extremes_(now_ms, hottest, hot_key, coldest, cold_key);
  const char *temp = hot_key.empty() ? "no_source" : "on";
  out.push_back({"temp_high", this->temp_high_c_ > 0.0f ? temp : "off"});
  out.push_back({"temp_low", this->temp_low_c_ > 0.0f ? temp : "off"});
  out.push_back({"rh_high", this->rh_high_pct_ <= 0.0f ? "off" : this->rh_alert_reading_(now_ms, rh, control_id) ? "on" : "no_source"});
  // Desvío respecto del objetivo: se lista con un control encendido de esa variable; off con el margen en 0.
  const auto relative = [&](const char *id, Variable variable, float limit) {
    bool listed = false, fresh = false;
    for (const auto &ctrl : this->controllers_) {
      const auto &cc = ctrl.config();
      if (!cc.enabled || cc.variable != variable) continue;
      listed = true;
      float value = NAN;
      fresh = fresh || source_value(this->signals_, cc.source, variable, now_ms, value);
    }
    if (listed) out.push_back({id, limit <= 0.0f ? "off" : fresh ? "on" : "no_source"});
  };
  relative("temp_relative", Variable::TEMP, this->relative_temp_c_);
  relative("rh_relative", Variable::RH, this->relative_rh_pct_);
  relative("co2_relative", Variable::CO2, static_cast<float>(this->relative_co2_ppm_));
  std::string seen;
  bool relay = false, unknown = false;
  const char *night = this->light_night_blocker_(wall);
  if (this->light_night_ms_ == 0) out.push_back({"light_night", "off"});
  else if (night != nullptr) out.push_back({"light_night", "unavailable", night});
  else out.push_back({"light_night", this->light_night_scan_(now_ms, seen, relay, unknown) ? "on" : "no_source"});
  if (this->lamp_drop_pct_ == 0) out.push_back({"lamp_drop", "off"});
  else {
    std::map<std::string, float> lux;
    bool stale = false;
    out.push_back({"lamp_drop", this->lamp_sensors_(now_ms, lux, stale) >= kLampMinSensors ? "on" : "no_source"});
  }
  // Puerta y falla: sin sensor del rol no se listan (no hay nada que configurar); con alguno sin lectura, no_source.
  const auto binary = [&](const char *id, const char *role, bool enabled) {
    if (this->config_.roles.count(role) == 0 || this->config_.roles.at(role).empty()) return;
    out.push_back({id, !enabled ? "off" : this->binary_unknown_(role, now_ms).empty() ? "on" : "no_source"});
  };
  binary("door", "puerta", this->door_open_ms_ != 0);
  binary("fault", "falla", true);
  // Los que no tienen ajuste: se listan cuando hay algo que vigilar.
  if (!this->sensors_.empty()) out.push_back({"no_reading", "on"});
  for (const auto &v : this->config_.virtuals)
    if (v.same_air && v.source.op == SourceOp::FIRST) {
      out.push_back({"pairs", "on"});
      break;
    }
  if (!this->output_views(now_ms).empty()) out.push_back({"manual_long", "on"});
  if (!this->duty_high_outputs_().empty())
    out.push_back(this->duty_high_pct_ == 0 ? AlertWatch{"duty_high", "off"}
                  : wall.valid ? AlertWatch{"duty_high", "on"} : AlertWatch{"duty_high", "unavailable", "no_clock"});
  if (this->co2_guarded_()) out.push_back({"co2_no_rise", "on"});
  return out;
}

void Room::check_binary_(uint32_t now_ms) {
  for (auto &entry : this->binary_watch_) {
    auto &watch = entry.second;
    if (!watch.on || watch.alerted) continue;
    const bool door = watch.role == "puerta";
    if (door && this->door_open_ms_ == 0) continue;  // sin aviso de puerta (de fábrica)
    const uint32_t on_ms = ms_since(watch.on_since_ms, now_ms);
    if (on_ms < (door ? this->door_open_ms_ : kFaultOnMs)) continue;
    watch.alerted = true;  // una vez por apertura o encendido, también si la pausa de avisos lo silencia
    const auto sensor = this->sensors_.find(entry.first);
    const std::string device = sensor == this->sensors_.end() ? device_of(entry.first) : sensor->second.source.device;
    if (this->alerts_.paused(device)) continue;
    const bool named = sensor != this->sensors_.end() && !sensor->second.source.name.empty();
    const std::string text = door ? "Puerta abierta hace " + std::to_string(on_ms / 60000U) + " min"
                                  : (named ? sensor->second.source.name : entry.first);
    this->alerts_.raise(watch.role + ":" + entry.first + "#" + std::to_string(watch.seq), text, now_ms, "", "",
                        door ? "Puerta cerrada" : text + ": normal de nuevo");
  }
}

void Room::set_alert_timing(uint32_t repeat_ms, uint32_t device_silent_ms, uint32_t sensor_no_reading_ms,
                            uint32_t signal_max_age_ms) {
  this->alerts_.set_timing(repeat_ms, device_silent_ms);
  this->sensor_no_reading_ms_ = sensor_no_reading_ms;
  this->signal_max_age_ms_ = signal_max_age_ms;
  this->signals_.set_max_age(signal_max_age_ms);
  this->sensor_minutes_.set_max_age(signal_max_age_ms);
}

// Equipos regulados que vigila el aviso «a tope», en orden de rol. El aire no: la página Aire lo deja prendido y le
// mueve la consigna, así que estaría al 100 % todos los días; su tiempo prendido no es el de su compresor.
std::vector<std::pair<std::string, std::string>> Room::duty_high_outputs_() const {
  static constexpr const char *kRoles[] = {"deshumidificador", "humidificador", "extractor", "calefactor"};
  std::vector<std::pair<std::string, std::string>> out;
  for (const char *role : kRoles) {
    const auto it = this->config_.roles.find(role);
    if (it != this->config_.roles.end())
      for (const auto &output : it->second) out.emplace_back(output, role);
  }
  return out;
}

// Aviso «a tope»: resumen al empezar el día local, no por hora. Si ayer un equipo regulado estuvo
// prendido al menos duty_high_pct_ % del día (tiempo prendido informado), un aviso por salida. No juzga si el equipo es
// efectivo. El resumen de ayer se cierra al día siguiente, sin «Se resolvió».
void Room::check_duty_high_(const WallTime &wall, uint32_t now_ms) {
  if (!wall.valid || (this->duty_high_day_known_ && wall.day == this->duty_high_day_)) return;
  this->duty_high_day_known_ = true;
  this->duty_high_day_ = wall.day;
  std::vector<std::string> previous;
  for (const auto &a : this->alerts_.active())
    if (a.first.compare(0, 7, "a-tope:") == 0) previous.push_back(a.first);
  for (const auto &key : previous) this->alerts_.clear(key, now_ms);
  if (this->duty_high_pct_ == 0) return;
  for (const auto &entry : this->duty_high_outputs_()) {
    const std::string &output = entry.first, &role = entry.second;
    const OutputDuty *duty = this->output_duty(output);
    uint32_t on_ms = 0;
    if (duty == nullptr || !duty->on_ms_of_day(static_cast<int64_t>(wall.day) - 1, on_ms)) continue;
    const uint32_t pct = static_cast<uint32_t>(static_cast<uint64_t>(on_ms) * 100U / (kSecondsPerDay * 1000ULL));
    const std::string device = this->output_device_(output);
    if (pct < this->duty_high_pct_ || this->alerts_.paused(device)) continue;
    // Con rótulo, el rótulo. Sin él el master la nombra por su rol con mayúscula («Deshumidificador», con lo que la
    // distingue de otra igual): acá va «el deshumidificador» y, si lo hay, lo que la distingue.
    std::string name = this->alerts_.display_name(output);
    std::string role_cap = role;
    if (!role_cap.empty()) role_cap[0] = static_cast<char>(role_cap[0] - 'a' + 'A');
    if (name == output) name = "el " + role;
    else if (!role.empty() && name.compare(0, role_cap.size(), role_cap) == 0) name = "el " + role + name.substr(role_cap.size());
    const char *tank = role == "deshumidificador" ? "tener el tanque lleno, " : role == "humidificador" ? "tener el tanque vacío, " : "tener ";
    this->alerts_.raise("a-tope:" + output, "Ayer " + name + " estuvo prendido " + std::to_string(pct) +
                        " % del tiempo: revisá el equipo (puede no dar abasto, " + tank + "una falla o estar apagado)", now_ms, "", device);
  }
}

void Room::check_lamps_restart_(const WallTime &wall, uint32_t now_ms) {
  const char *alert = "lamparas-no-prenden";
  const std::string &lamps = this->config_.light_lamps_key;
  const bool pending = this->lamps_restart_ == LampsRestart::DELIVERED && this->lighting_.power_wanted_now(wall, now_ms);
  if (!pending) {
    bool on = false;
    if (this->observed(lamps, on) && on)
      this->alerts_.recover(alert, now_ms);
    else
      this->alerts_.clear(alert, now_ms);
    return;
  }
  // El nodo contestó 200 y las lámparas no aparecen: descartó la orden o las cortaron durante el escalonado. Sólo avisa:
  // otro ON podría pisar un corte hecho en el equipo.
  const uint32_t held = ms_since(this->lamps_restart_step_ms_, now_ms);
  if (held < kLampsSeenMs) return;
  const std::string name = this->alerts_.display_name(lamps);
  const std::string text = name + " no prendió después de reiniciarse su nodo: aceptó la orden hace " +
                           std::to_string(held / 60000U) + " min y sigue apagada";
  const bool active = this->alerts_.active().count(alert) != 0;
  const bool sent = this->alerts_.raise(alert, text, now_ms, "", "", name + " prendió");
  if (!active || sent) this->log_(LogKind::EVENT, alert, text, alert, wall, now_ms);
}

void Room::check_light_off_(const WallTime &wall, uint32_t now_ms) {
  const char *alert = "luz-apagada";
  // Con la regla «Lámparas antes del día» puede no haber clave de alimentación: alimenta la salida de la regla.
  const std::string &power = this->config_.light_power_key.empty() ? this->config_.light_lamps_key
                                                                   : this->config_.light_power_key;
  const std::string device = this->output_device_(power);
  const Light &light = this->light();
  // Un estado viejo se olvida: apagada es que el nodo lo está diciendo («Preparando luces» incluido).
  bool on = false;
  const bool known = this->observed(power, on);
  const Resolution wanted = this->arbiter_.resolve(power);
  const bool asked = (wanted.known && !wanted.on) || this->output_paused(power);
  // De ese reinicio avisa lamparas-no-prenden.
  const bool restarted = this->lamps_restart_ == LampsRestart::DELIVERED && power == this->config_.light_lamps_key;
  const bool missing = !device.empty() && light.mode() == LightMode::SCHEDULE && light.state() == LightState::ON &&
                       !this->lighting_.maintenance() && known && !on && !asked && !restarted &&
                       !this->alerts_.device_silent(device, now_ms);
  if (!missing) {
    this->light_off_ms_.reset();
    if (on)
      this->alerts_.recover(alert, now_ms);
    else
      this->alerts_.clear(alert, now_ms);
    return;
  }
  if (!this->light_off_ms_) this->light_off_ms_ = now_ms;
  if (ms_since(*this->light_off_ms_, now_ms) < kLampsSeenMs) return;
  const std::string name = this->alerts_.display_name(power);
  const std::string text = name + " lleva más de 10 min sin prender en horario de luz";
  const bool active = this->alerts_.active().count(alert) != 0;
  const bool sent = this->alerts_.raise(alert, text, now_ms, "", device, name + " prendió");
  if (!active || sent) this->log_(LogKind::EVENT, alert, text, alert, wall, now_ms);
}

void Room::alert_long_manual_(uint32_t now_ms) {
  std::set<std::string> manual_long;
  for (const auto &v : this->output_views(now_ms)) {
    if (v.manual && v.since_s > 12U * 3600U) {
      const std::string key = "manual-largo:" + v.key;
      manual_long.insert(key);
      this->alerts_.raise(key, this->alerts_.display_name(v.key) + " está en manual hace más de 12 h", now_ms);
    }
  }
  std::vector<std::string> resolved;
  for (const auto &a : this->alerts_.active())
    if (a.first.compare(0, 13, "manual-largo:") == 0 && !manual_long.count(a.first)) resolved.push_back(a.first);
  for (const auto &key : resolved) this->alerts_.clear(key, now_ms);
}

}  // namespace cp
