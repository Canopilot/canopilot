#include "aire_setpoint.h"

#include <algorithm>
#include <cstdio>

namespace cp {

namespace {
constexpr uint32_t kMinuteMs = 60000U;
constexpr uint32_t kNoCanopyMs = 30 * kMinuteMs;
constexpr float kResponseSetpointDropC = 3.0f;
constexpr float kResponseCanopyDropC = 0.3f;
constexpr float kOutletCoolingDeltaC = 6.0f;
constexpr float kOutletNoCoolingDeltaC = 3.0f;
constexpr float kLearnImprovementC = 0.2f;
constexpr float kReprobeDriftC = 0.3f;
constexpr uint32_t kDehuSharePct = 90;  // prendido (o apagado) desde esta parte de la ventana, el deshu ya no da más

const char *no_response_text(float mean, float outlet) {
  const float delta = mean - outlet;
  if (delta >= kOutletCoolingDeltaC) return "El aire está enfriando pero no le alcanza la potencia";
  if (delta < kOutletNoCoolingDeltaC)
    return "El aire no está enfriando: revisar que reciba la señal (prendido, en Frío, LED)";
  return "El aire no logra bajar la temperatura. Puede que no reciba la señal (revisar que esté prendido, en Frío, "
         "y la posición del LED) o que no le alcance la potencia";
}
// "25", "24,5": la coma decimal de la web, sin ",0".
std::string grados(float value) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(value));
  std::string s(buf);
  if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
  for (auto &c : s)
    if (c == '.') c = ',';
  return s + " °C";
}
// Con la consigna quieta en la mínima nada prueba que la señal no llegue: sólo los datos.
std::string at_floor_text(float setpoint, float mean, float target) {
  return "El aire está en su mínima, " + grados(setpoint) + ", y el canopy sigue en " + grados(mean) + "; objetivo " +
         grados(target);
}
std::string kilopascales(float value) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%.2f", static_cast<double>(value));
  std::string s(buf);
  for (auto &c : s)
    if (c == '.') c = ',';
  return s + " kPa";
}
const char *franja_phrase(AireFranja franja) {
  return franja == AireFranja::DAY ? "del día" : franja == AireFranja::NIGHT ? "de la noche" : "de la franja";
}
}  // namespace

const char *to_string(AireMode mode) {
  switch (mode) {
    case AireMode::PHASE: return "phase";
    case AireMode::FIXED: return "fixed";
    case AireMode::MANUAL: return "manual";
    default: return "legacy";
  }
}

AireMode AireSetpointConfig::active_mode() const {
  if (!this->enabled) return AireMode::MANUAL;
  if (this->mode != AireMode::LEGACY) return this->mode;
  return std::isfinite(this->fixed_day_c) && std::isfinite(this->fixed_night_c) ? AireMode::FIXED : AireMode::PHASE;
}

const char *to_string(AireFranja franja) {
  switch (franja) {
    case AireFranja::DAY: return "dia";
    case AireFranja::NIGHT: return "noche";
    default: return "";
  }
}

const char *to_string(AireIdle idle) {
  switch (idle) {
    case AireIdle::DISABLED: return "apagado";
    case AireIdle::NO_AIRE: return "sin_aire";
    case AireIdle::SETUP: return "sin_configurar";
    case AireIdle::SEARCHING: return "buscando";
    case AireIdle::FORCED_OFF: return "apagado_forzado";
    case AireIdle::NO_RESPONSE: return "sin_respuesta";
    case AireIdle::NO_CANOPY: return "sin_canopy";
    case AireIdle::NO_CONTACT: return "sin_contacto";
    default: return "";
  }
}

const char *to_string(AireVia via) {
  switch (via) {
    case AireVia::NODE: return "nodo";
    case AireVia::CLIMATE: return "climate";
    case AireVia::IRHVAC: return "irhvac";
    default: return "";
  }
}

const char *to_string(AireWhy why) {
  switch (why) {
    case AireWhy::CONTROL: return "control";
    case AireWhy::FRANJA: return "franja";
    case AireWhy::FIXED: return "fija";
    case AireWhy::LIMIT: return "limite";
    case AireWhy::EMERGENCY: return "emergencia";
    case AireWhy::EMERGENCY_EXIT: return "fin_emergencia";
    case AireWhy::NO_RESPONSE: return "sin_respuesta";
    case AireWhy::NO_CANOPY: return "sin_canopy";
    case AireWhy::VPD_LOW: return "vpd_bajo";
    case AireWhy::VPD_HIGH: return "vpd_alto";
    default: return "";
  }
}

void AireSetpoint::set_config(const AireSetpointConfig &config) {
  if (this->config_.mode != config.mode || this->config_.enabled != config.enabled ||
      this->config_.points != config.points) {
    this->started_ = false;
    this->resent_once_ = false;
    this->buckets_.clear();
    this->last_value_ = NAN;
    this->stable_setpoint_c_ = NAN;
    this->reset_reprobe_();
  }
  if (!this->started_ || this->config_.no_response_min != config.no_response_min ||
      this->config_.min_c != config.min_c || this->config_.max_c != config.max_c ||
      this->config_.window_min != config.window_min || this->config_.band_c != config.band_c) {
    this->reset_response_();
    this->reset_reprobe_();
  }
  if (this->config_.door_settle_min != config.door_settle_min) this->buckets_.clear();
  if (this->config_.franja_settle_min != config.franja_settle_min) this->reset_reprobe_();
  this->config_ = config;
}

void AireSetpoint::idle(AireIdle why, uint32_t now_ms) {
  if (!this->paused_) {
    this->paused_ = true;
    this->paused_since_ms_ = now_ms;
    this->resume_c_ = std::isfinite(this->stable_setpoint_c_) ? this->stable_setpoint_c_ : this->last_value_;
    this->resume_franja_ = this->franja_;
    this->resume_ok_ = !this->emergency_;  // la consigna de una emergencia es el piso: no hay qué retomar
  }
  // Sólo un corte del nodo se retoma; un apagado forzado, una búsqueda de protocolo o un cambio de equipo, no.
  if (why != AireIdle::NO_CONTACT && why != AireIdle::SETUP) this->resume_ok_ = false;
  this->idle_ = why;
  this->started_ = false;
  this->resent_once_ = false;
  // La alarma y las muestras del canopy no se borran: la sala sigue calentándose aunque no se maneje la consigna.
  this->emergency_ = false;
  this->why_ = AireWhy::NONE;
  this->franja_ = AireFranja::UNKNOWN;
  this->last_text_.clear();
  this->reset_response_();
  this->before_emergency_c_ = NAN;
  this->last_value_ = NAN;
  this->stable_setpoint_c_ = NAN;
  this->reset_reprobe_();
}

void AireSetpoint::watch_alarm(const AireSetpointInput &in) {
  this->sample_(in);
  float hot = NAN;
  if (!this->mean_(in.now_ms, this->config_.emergency_min, false, 0.8f, hot)) return;
  if (!this->alarm_ && hot >= this->config_.alarm_c) this->alarm_ = true;
  else if (this->alarm_ && hot < this->config_.alarm_c - kAireAlarmReleaseC) this->alarm_ = false;
}

float AireSetpoint::best(AireFranja franja) const {
  return franja == AireFranja::DAY ? this->best_day_c_ : franja == AireFranja::NIGHT ? this->best_night_c_ : NAN;
}

void AireSetpoint::restore_learning(std::vector<LearnedError> entries) {
  this->learned_errors_ = std::move(entries);
  this->learning_dirty_ = false;
  this->learning_clock_valid_ = false;
  this->restore_pending_ = !this->learned_errors_.empty();
  this->best_day_c_ = this->best_night_c_ = NAN;
}

void AireSetpoint::validate_learning(AireFranja franja, float target_c, int64_t epoch_s) {
  const bool clock_valid = epoch_s > 0;
  const bool clock_changed = clock_valid != this->learning_clock_valid_;
  this->learning_clock_valid_ = clock_valid;
  // Lo aprendido es dónde quedó el canopy con cada consigna, no depende del objetivo: si el objetivo cambia
  // (gradiente, otra fase) se vuelve a comparar contra el nuevo en vez de tirarlo. Sólo lo viejo caduca.
  bool target_changed = false;
  if (franja == AireFranja::DAY || franja == AireFranja::NIGHT) {
    float &stored = franja == AireFranja::DAY ? this->target_day_c_ : this->target_night_c_;
    const float next = std::isfinite(target_c) ? target_c : NAN;
    target_changed = std::isfinite(stored) != std::isfinite(next) || (std::isfinite(next) && stored != next);
    stored = next;
  }
  auto &entries = this->learned_errors_;
  const auto old_size = entries.size();
  entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const LearnedError &e) {
    return clock_valid && (e.measured_at <= 0 || e.measured_at > epoch_s ||
        epoch_s - e.measured_at > static_cast<int64_t>(this->config_.learn_max_age_h) * 3600);
  }), entries.end());
  if (entries.size() != old_size || target_changed) this->reset_reprobe_();
  if (entries.size() != old_size) this->learning_dirty_ = true;
  if (entries.size() != old_size || clock_changed || target_changed) this->update_best_();
}

float AireSetpoint::target_(AireFranja franja) const {
  return franja == AireFranja::DAY ? this->target_day_c_ : franja == AireFranja::NIGHT ? this->target_night_c_ : NAN;
}

// Error de lo aprendido contra el objetivo de hoy de su franja: dónde quedó el canopy menos el objetivo actual.
float AireSetpoint::error_now_(const LearnedError &entry) const {
  const float target = this->target_(entry.franja);
  return std::isfinite(target) ? entry.target_c + entry.error_c - target : NAN;
}

float AireSetpoint::learned_error_(float setpoint_c) const {
  if (!this->learning_clock_valid_) return NAN;
  for (const auto &entry : this->learned_errors_)
    if (entry.franja == this->franja_ && std::fabs(entry.setpoint_c - setpoint_c) < 0.01f)
      return this->error_now_(entry);
  return NAN;
}

void AireSetpoint::update_best_() {
  for (const auto franja : {AireFranja::DAY, AireFranja::NIGHT}) {
    float error = INFINITY;
    float value = NAN;
    if (this->learning_clock_valid_) {
      for (const auto &entry : this->learned_errors_) {
        const float now_error = this->error_now_(entry);
        if (entry.franja != franja || !std::isfinite(now_error) || std::fabs(now_error) >= error) continue;
        error = std::fabs(now_error);
        value = entry.setpoint_c;
      }
    }
    // La emergencia conserva su retorno hasta que cambia la evidencia o su validez.
    if (franja == AireFranja::DAY) this->best_day_c_ = value;
    else this->best_night_c_ = value;
  }
}

void AireSetpoint::learn_error_(float setpoint_c, float error_c, float target_c, int64_t epoch_s) {
  if (epoch_s <= 0) return;  // sin hora real no inventa la edad de una medición
  auto entry = std::find_if(this->learned_errors_.begin(), this->learned_errors_.end(), [&](const LearnedError &e) {
    return e.franja == this->franja_ && std::fabs(e.setpoint_c - setpoint_c) < 0.01f;
  });
  if (entry == this->learned_errors_.end()) {
    this->learned_errors_.push_back({this->franja_, setpoint_c, error_c, target_c, epoch_s});
    this->learning_dirty_ = true;
  } else {
    // Promedia dónde quedó el canopy, aunque la medición vieja fuera contra otro objetivo.
    const float next_error = (entry->target_c + entry->error_c - target_c + error_c) * 0.5f;
    if (entry->error_c != next_error || entry->measured_at != epoch_s || entry->target_c != target_c) {
      entry->error_c = next_error;
      entry->measured_at = epoch_s;
      entry->target_c = target_c;
      this->learning_dirty_ = true;
    }
  }
  this->update_best_();
}

void AireSetpoint::reset_reprobe_() {
  this->reprobe_neighbor_c_ = NAN;
  this->reprobe_count_ = 0;
}

float AireSetpoint::fixed(AireFranja franja) const {
  if (this->config_.mode == AireMode::PHASE || this->config_.active_mode() == AireMode::MANUAL) return NAN;
  return franja == AireFranja::DAY ? this->config_.fixed_day_c
                                   : franja == AireFranja::NIGHT ? this->config_.fixed_night_c : NAN;
}

namespace {
// IRac::isProtocolSupported (IRremoteESP8266, src/IRac.cpp); Tasmota IR la usa para IRHVAC.
constexpr const char *kIrhvacVendors[] = {
    "AIRTON", "AIRWELL", "AMCOR", "ARGO", "BOSCH144", "CARRIER_AC64", "COOLIX", "CORONA_AC", "DAIKIN", "DAIKIN128",
    "DAIKIN152", "DAIKIN160", "DAIKIN176", "DAIKIN2", "DAIKIN216", "DAIKIN312", "DAIKIN64", "DELONGHI_AC", "ECOCLIM",
    "ELECTRA_AC", "EUROM", "FUJITSU_AC", "GOODWEATHER", "GREE", "HAIER_AC", "HAIER_AC160", "HAIER_AC176",
    "HAIER_AC_YRW02", "HITACHI_AC", "HITACHI_AC1", "HITACHI_AC264", "HITACHI_AC296", "HITACHI_AC344",
    "HITACHI_AC424", "KELON", "KELVINATOR", "LG", "LG2", "MIDEA", "MIRAGE", "MITSUBISHI_AC", "MITSUBISHI112",
    "MITSUBISHI136", "MITSUBISHI_HEAVY_88", "MITSUBISHI_HEAVY_152", "NEOCLIMA", "PANASONIC_AC", "PANASONIC_AC32",
    "RHOSS", "SAMSUNG_AC", "SANYO_AC", "SANYO_AC88", "SHARP_AC", "TCL112AC", "TECHNIBEL_AC", "TECO", "TEKNOPOINT",
    "TOSHIBA_AC", "TRANSCOLD", "TROTEC", "TROTEC_3550", "TRUMA", "VESTEL_AC", "VOLTAS", "YORK", "WHIRLPOOL_AC"};
}  // namespace

const char *const *irhvac_vendors(size_t &count) {
  count = sizeof(kIrhvacVendors) / sizeof(kIrhvacVendors[0]);
  return kIrhvacVendors;
}

bool irhvac_vendor_known(const std::string &vendor) {
  size_t count = 0;
  const char *const *vendors = irhvac_vendors(count);
  return std::any_of(vendors, vendors + count, [&](const char *v) { return vendor == v; });
}

AireSetpointRange aire_setpoint_range(float min_c, float max_c, float step_c) {
  const float min = std::isfinite(min_c) ? min_c : 18.0f;
  const float max = std::isfinite(max_c) ? max_c : std::max(min, 28.0f);
  if (max < min) return {18.0f, 28.0f, 1.0f};
  return {min, max, std::isfinite(step_c) && step_c > 0.0f ? step_c : 1.0f};
}

bool AireSetpointRange::accepts(float value) const {
  return value >= this->min_c && value <= this->max_c && std::fabs(value - this->nearest(value)) < 0.0001f;
}

float AireSetpointRange::nearest(float value) const {
  const float steps = std::round((value - this->min_c) / this->step_c);
  const float last = std::floor((this->max_c - this->min_c) / this->step_c + 0.0001f);
  return std::min(this->max_c, this->min_c + std::clamp(steps, 0.0f, last) * this->step_c);
}

float AireSetpoint::clamp_(float value, const AireSetpointInput &in) const {
  auto range = aire_setpoint_range(in.device_min_c, in.device_max_c, in.device_step_c);
  if (this->config_.active_mode() == AireMode::PHASE && !std::isfinite(this->fixed(this->franja_))) {
    const float steps = std::max(0.0f, std::ceil((this->config_.min_c - range.min_c) / range.step_c - 0.0001f));
    const float floor = range.min_c + steps * range.step_c;
    range.max_c = std::min(this->config_.max_c, range.max_c);
    if (floor > range.max_c) return NAN;  // el rango del equipo y el de rutina no comparten una consigna
    value = std::max(floor, value);
  } else if (this->config_.mode != AireMode::FIXED) {
    const float floor = range.nearest(kAireFloorC);
    range.max_c = std::clamp(this->config_.max_c, floor, range.max_c);
    value = std::max(floor, value);
  }
  return range.nearest(value);
}

void AireSetpoint::reset_response_() {
  this->response_samples_.clear();
  this->response_hold_c_ = NAN;
  this->response_lowered_ = false;
}

bool AireSetpoint::hold_for_response_(const AireSetpointInput &in, float mean, float floor_c) {
  if (std::isfinite(this->response_hold_c_)) {
    if (!(mean <= this->response_hold_c_ - kResponseCanopyDropC)) return true;
    this->reset_response_();
    return false;
  }
  if (!std::isfinite(mean)) return false;
  if (!(mean > in.target_c + this->config_.band_c)) {
    this->response_samples_.clear();
    return false;
  }
  auto &samples = this->response_samples_;
  const uint32_t now = in.now_ms;
  const uint32_t window_ms = this->config_.no_response_min * kMinuteMs;
  if (samples.empty() || now - samples.back().at_ms >= kMinuteMs) samples.push_back({now, mean, in.setpoint_c});
  while (samples.size() > 1 && now - samples[1].at_ms >= window_ms) samples.pop_front();
  const auto &start = samples.front();
  const uint32_t age = now - start.at_ms;
  const bool lowered = start.setpoint_c - in.setpoint_c >= kResponseSetpointDropC;
  const bool at_floor = std::fabs(in.setpoint_c - floor_c) < 0.01f;
  if (age < window_ms || age > window_ms + kMinuteMs || (!lowered && !at_floor) ||
      mean <= start.canopy_c - kResponseCanopyDropC)
    return false;
  this->response_hold_c_ = mean;
  this->response_lowered_ = lowered;
  return true;
}

void AireSetpoint::hold_without_canopy_(const AireSetpointInput &in, AireIdle previous, AireSetpointActions &out) {
  const float best = this->best(this->franja_);
  const float next = std::isfinite(best) ? this->clamp_(best, in) : NAN;
  const float reported = in.have_setpoint ? in.setpoint_c : NAN;
  const float held = std::isfinite(next) ? next : reported;
  this->idle_ = AireIdle::NO_CANOPY;
  this->why_ = AireWhy::NO_CANOPY;
  this->last_text_ = std::isfinite(held) ? "Sin dato del canopy: el aire quedó en " + grados(held)
                                         : "Sin dato del canopy: el nodo no informó la consigna";
  this->want_(next, this->why_, this->last_text_, in, out);
  if (!out.set && previous != this->idle_) out.text = this->last_text_;
}

void AireSetpoint::sample_(const AireSetpointInput &in) {
  // Mirar el flanco incluso sin temperatura: la espera se ancla al cierre, no a la próxima lectura del canopy.
  if (in.door_open) {
    this->door_was_open_ = true;
    this->door_settling_ = false;
  } else if (this->door_was_open_) {
    this->door_was_open_ = false;
    this->door_settling_ = true;
    this->door_closed_ms_ = in.now_ms;
  }
  if (this->door_settling_ && in.now_ms - this->door_closed_ms_ >= this->config_.door_settle_min * kMinuteMs)
    this->door_settling_ = false;
  this->control_sample_allowed_ = !in.door_open && !this->door_settling_;
  if (!this->control_sample_allowed_) {
    this->reset_response_();
    this->reset_reprobe_();
  }
  // Un estado desconocido en el medio no cuenta como apagado: el prendido que sigue no abre un ciclo.
  const bool dehu_rise = in.dehu == AireDehu::ON && this->dehu_last_ == AireDehu::OFF;
  this->dehu_last_ = in.dehu;
  const uint32_t minute = in.now_ms / 60000U;
  while (!this->buckets_.empty() && minute - this->buckets_.front().minute > 60U) this->buckets_.pop_front();
  if (!in.have_temp || !std::isfinite(in.temp_c)) return;
  if (this->buckets_.empty() || this->buckets_.back().minute != minute) {
    Bucket b;
    b.minute = minute;
    this->buckets_.push_back(b);
  }
  Bucket &b = this->buckets_.back();
  b.sum_all += in.temp_c;
  b.n_all++;
  if (dehu_rise) b.dehu_rise = true;
  if (this->control_sample_allowed_) {
    b.sum_closed += in.temp_c;
    b.n_closed++;
    if (std::isfinite(in.vpd_kpa)) {
      b.sum_vpd += in.vpd_kpa;
      b.n_vpd++;
    }
    if (in.dehu != AireDehu::UNKNOWN) {
      b.n_dehu++;
      if (in.dehu == AireDehu::ON) b.n_dehu_on++;
    }
  }
}

bool AireSetpoint::mean_(uint32_t now_ms, uint32_t minutes, bool closed_only, float need, float &out) const {
  const uint32_t minute = now_ms / 60000U;
  double sum = 0.0;
  uint32_t n = 0;
  uint32_t with_data = 0;
  for (const auto &b : this->buckets_) {
    if (minute - b.minute >= minutes) continue;
    const uint32_t bn = closed_only ? b.n_closed : b.n_all;
    if (bn == 0) continue;
    sum += closed_only ? b.sum_closed : b.sum_all;
    n += bn;
    with_data++;
  }
  if (n == 0 || static_cast<float>(with_data) < need * static_cast<float>(minutes)) return false;
  out = static_cast<float>(sum / n);
  return std::isfinite(out);
}

bool AireSetpoint::vpd_care_ready_(const AireSetpointInput &in) const {
  return this->config_.vpd_care && this->control_sample_allowed_ && in.epoch_s > 0 && in.dehu != AireDehu::UNKNOWN &&
         std::isfinite(in.vpd_kpa) && std::isfinite(in.vpd_target_kpa) && std::isfinite(in.vpd_band_kpa);
}

// Cuántos minutos suman los últimos ciclos enteros del deshu (de prendido a prendido, en la última hora) hasta cubrir
// window_min; 0 si no cicló lo suficiente. La ventana de ese largo termina ahora: en una señal que se repite, la media
// de un período entero es la misma desde cualquier fase, y así no decide con datos viejos si el deshu dejó de ciclar.
// No puede empezar antes de la última consigna ni de la franja: mezclaría dos equilibrios y corregiría de más.
uint32_t AireSetpoint::dehu_cycles_min_(uint32_t now_ms) const {
  bool found = false;
  uint32_t last = 0, minutes = 0;
  for (auto b = this->buckets_.rbegin(); b != this->buckets_.rend() && minutes < this->config_.window_min; ++b) {
    if (!b->dehu_rise) continue;
    if (found) minutes = last - b->minute;
    else last = b->minute;
    found = true;
  }
  if (minutes < this->config_.window_min) return 0;
  const uint32_t settled = std::min(now_ms - this->stable_since_ms_, now_ms - this->franja_since_ms_);
  return (minutes - 1U) * kMinuteMs + now_ms % kMinuteMs <= settled ? minutes : 0;
}

// Cuidar el VPD: true si la consigna se queda donde está en vez de ir a `next`. Pide dato en el 60 % de los minutos,
// como la media de temperatura. El deshu tiene que haber estado prendido (o apagado) en el 90 % de lo medido con la
// puerta cerrada: lo que no se sabe cuenta en contra.
bool AireSetpoint::hold_for_vpd_(const AireSetpointInput &in, uint32_t minutes, float next, const std::string &head,
                                 AireWhy previous, AireSetpointActions &out) {
  if (!std::isfinite(next) || std::fabs(next - in.setpoint_c) < 0.01f) return false;
  const uint32_t minute = in.now_ms / kMinuteMs;
  double sum = 0.0;
  uint32_t n = 0, with_vpd = 0, known = 0, on = 0, with_dehu = 0, closed = 0;
  for (const auto &b : this->buckets_) {
    if (minute - b.minute >= minutes) continue;
    sum += b.sum_vpd;
    n += b.n_vpd;
    with_vpd += b.n_vpd > 0;
    known += b.n_dehu;
    on += b.n_dehu_on;
    with_dehu += b.n_dehu > 0;
    closed += b.n_closed;
  }
  if (std::min(with_vpd, with_dehu) * 10U < minutes * 6U) return false;
  const float vpd = static_cast<float>(sum / n);
  const float half = in.vpd_band_kpa * 0.5f;
  const bool raises = next > in.setpoint_c;
  if (raises ? !(vpd < in.vpd_target_kpa - half) : !(vpd > in.vpd_target_kpa + half)) return false;
  const uint32_t share = raises ? on : known - on;
  if (share * 100U < closed * kDehuSharePct) return false;
  const std::string pct = std::to_string((on * 100U + known / 2U) / known) + " %";
  this->why_ = raises ? AireWhy::VPD_LOW : AireWhy::VPD_HIGH;
  this->last_text_ = head + ": VPD " + (raises ? "bajo" : "alto") + " (" + kilopascales(vpd) +
                     ") con el deshumidificador al " + pct + ", no " + (raises ? "sube" : "baja") + " de " +
                     grados(in.setpoint_c) + ".";
  this->reset_reprobe_();
  if (previous != this->why_) out.text = this->last_text_;  // al historial, sólo cuando empieza
  return true;
}

AireWhy AireSetpoint::release_vpd_hold_() {
  if (this->why_ != AireWhy::VPD_LOW && this->why_ != AireWhy::VPD_HIGH) return AireWhy::NONE;
  const AireWhy previous = this->why_;
  this->why_ = AireWhy::NONE;
  this->last_text_.clear();
  return previous;
}

float AireSetpoint::window_mean(uint32_t now_ms) const {
  float m = NAN;
  return this->mean_(now_ms, this->config_.window_min, true, 0.6f, m) ? m : NAN;
}

float AireSetpoint::emergency_mean(uint32_t now_ms) const {
  float m = NAN;
  return this->mean_(now_ms, this->config_.emergency_min, false, 0.8f, m) ? m : NAN;
}

uint32_t AireSetpoint::next_step_ms(uint32_t now_ms) const {
  if (!this->started_ || this->idle_ != AireIdle::NONE || this->emergency_ || this->config_.active_mode() == AireMode::MANUAL ||
      this->config_.mode == AireMode::FIXED ||
      std::isfinite(this->fixed(this->franja_)))
    return 0;
  const uint32_t step = this->config_.step_min * 60000U;
  const uint32_t elapsed = now_ms - this->last_change_ms_;
  return elapsed >= step ? 0 : step - elapsed;
}

void AireSetpoint::want_(float value, AireWhy why, const std::string &text, const AireSetpointInput &in,
                         AireSetpointActions &out) {
  if (!std::isfinite(value)) return;
  // Sin nada que mandar, el motivo igual pasa a ser éste: si no, la web sigue mostrando el de antes.
  const bool already = (in.have_setpoint && std::fabs(in.setpoint_c - value) < 0.01f) ||
                       (std::isfinite(this->last_value_) && std::fabs(this->last_value_ - value) < 0.01f &&
                        in.now_ms - this->last_sent_ms_ < kAireRetryMs);
  if (already) {
    this->why_ = why;
    this->last_text_ = text;
    return;
  }
  out.set = true;
  out.value = value;
  out.text = text;
  this->last_value_ = value;
  this->last_sent_ms_ = in.now_ms;
  // Se parte de la orden; si el nodo informa otra consigna, step() reinicia esta espera.
  this->stable_setpoint_c_ = value;
  this->stable_since_ms_ = in.now_ms;
  this->reset_reprobe_();
  this->why_ = why;
  this->last_text_ = text;
}

// Al entrar en una franja sin fija, la consigna salta en el acto (no espera al control):
// - con algo aprendido, la consigna que dejó el canopy más cerca del objetivo de hoy; si igual quedó fuera de la
//   banda y el vecino no se probó, se corre hacia el objetivo lo mismo que corregiría el control;
// - sin nada aprendido, la consigna actual corrida lo mismo que cambia el objetivo entre franjas (27 → 23: 4 menos).
// Con vpd_care, el salto se queda en la consigna de ahora si la sala ya está en la banda sana del objetivo nuevo y el
// VPD pide no moverla.
void AireSetpoint::enter_franja_(const AireSetpointInput &in, AireFranja previous, const std::string &pasa,
                                 bool vpd_care, AireSetpointActions &out) {
  const auto jump = [&](float next, const std::string &text) {
    if (vpd_care && std::fabs(this->window_mean(in.now_ms) - in.target_c) <= this->config_.healthy_c &&
        this->hold_for_vpd_(in, this->config_.window_min, next, pasa, AireWhy::NONE, out))
      return;
    this->want_(next, AireWhy::FRANJA, text, in, out);
  };
  const float best = this->best(this->franja_);
  if (std::isfinite(best)) {
    const float err = this->learned_error_(best);
    float next = this->clamp_(best, in);
    std::string why = ", la mejor conocida " + std::string(franja_phrase(this->franja_)) + ".";
    const float step = std::isfinite(err) ? std::min(std::max(1.0f, std::round(std::fabs(err))),
                                                     std::max(1.0f, this->config_.step_max_c)) : 0.0f;
    // Correr un paso sólo mejora si el error pasa de medio paso: con -0,45 y paso de 1 quedaría en +0,55.
    if (std::isfinite(err) && std::fabs(err) > std::max(this->config_.band_c, 0.5f * step)) {
      const float shifted = this->clamp_(err > 0.0f ? best - step : best + step, in);
      if (std::fabs(shifted - best) >= 0.01f && !std::isfinite(this->learned_error_(shifted))) {
        next = shifted;
        why = ": con " + grados(best) + " el canopy quedó en " + grados(in.target_c + err) + " y el objetivo es " +
              grados(in.target_c) + ".";
      }
    }
    jump(next, pasa + ": consigna " + grados(next) + why);
    return;
  }
  if (this->config_.active_mode() != AireMode::PHASE || !std::isfinite(in.target_c)) return;
  const float before = this->target_(previous);  // NaN tras un reinicio o una pausa: no inventa
  if (!std::isfinite(before)) return;
  const float delta = std::round(in.target_c - before);
  if (std::fabs(delta) < 0.5f) return;
  const float next = this->clamp_(in.setpoint_c + delta, in);
  jump(next, pasa + ": consigna " + grados(next) + ", corrida " + grados(std::fabs(delta)) +
                 (delta < 0.0f ? " abajo" : " arriba") + " como el objetivo (" + grados(before) + " → " +
                 grados(in.target_c) + "), sin nada aprendido " + franja_phrase(this->franja_) + " todavía.");
}

AireSetpointActions AireSetpoint::step(const AireSetpointInput &in) {
  AireSetpointActions out;
  this->validate_learning(in.franja, in.target_c, in.epoch_s);
  const bool manual = this->config_.active_mode() == AireMode::MANUAL;
  const AireIdle previous_idle = this->idle_;
  this->idle_ = AireIdle::NONE;
  // Una pausa corta (el nodo se reinició o se cortó un rato) no es un cambio de franja: retoma lo que tenía.
  // Se decide recién con la franja y la consigna del nodo conocidas: antes no hay qué retomar ni a qué mandar.
  const bool pause_done = this->paused_ && in.franja != AireFranja::UNKNOWN && in.have_setpoint &&
                          std::isfinite(in.setpoint_c);
  const uint32_t paused_min = (in.now_ms - this->paused_since_ms_) / 60000U;
  const AireFranja paused_franja = pause_done ? this->resume_franja_ : AireFranja::UNKNOWN;
  const bool resume = pause_done && this->resume_ok_ && in.now_ms - this->paused_since_ms_ <= kAireResumeMs &&
                      in.franja == this->resume_franja_ && std::isfinite(this->resume_c_);
  if (pause_done) this->paused_ = false;
  if (this->why_ == AireWhy::NO_CANOPY || this->why_ == AireWhy::NO_RESPONSE) {
    this->why_ = AireWhy::NONE;
    this->last_text_.clear();
  }
  const uint32_t now = in.now_ms;
  if (!this->started_) {
    this->started_ = true;
    this->last_change_ms_ = now;
    this->last_canopy_ms_ = now;
    this->stable_setpoint_c_ = NAN;
  }
  if (previous_idle != AireIdle::NONE || this->emergency_) this->reset_reprobe_();
  // Tras una orden, el nodo sigue informando la consigna vieja unos segundos: eso no reinicia la espera de
  // estabilidad. Si no confirma en 2 min, manda lo que informa.
  const bool awaiting_ack = std::isfinite(this->last_value_) &&
                            std::fabs(this->stable_setpoint_c_ - this->last_value_) < 0.01f &&
                            now - this->last_sent_ms_ < 2 * kAireRetryMs;
  if (!in.have_setpoint || !std::isfinite(in.setpoint_c)) {
    this->stable_setpoint_c_ = NAN;
    this->reset_reprobe_();
  } else if (!std::isfinite(this->stable_setpoint_c_) ||
             (std::fabs(in.setpoint_c - this->stable_setpoint_c_) >= 0.01f && !awaiting_ack)) {
    this->stable_setpoint_c_ = in.setpoint_c;
    this->stable_since_ms_ = now;
    this->reset_reprobe_();
  }
  if (in.have_temp) this->last_canopy_ms_ = now;
  this->sample_(in);
  const bool franja_changed = in.franja != AireFranja::UNKNOWN && in.franja != this->franja_;
  const AireFranja previous_franja = this->franja_;
  if (franja_changed) {
    this->franja_ = in.franja;
    this->franja_since_ms_ = now;
    this->reset_response_();
    this->reset_reprobe_();
  }
  const bool dynamic = this->config_.active_mode() == AireMode::PHASE && !std::isfinite(this->fixed(this->franja_));
  if (franja_changed || !dynamic || !this->config_.vpd_care) this->release_vpd_hold_();
  const bool no_canopy = dynamic && !in.have_temp && now - this->last_canopy_ms_ >= kNoCanopyMs;
  float hot = NAN;
  const bool have_hot = !no_canopy && this->mean_(now, this->config_.emergency_min, false, 0.8f, hot);
  if (no_canopy) {
    this->emergency_ = false;
    this->alarm_ = false;
    this->before_emergency_c_ = NAN;
    this->reset_response_();
  }
  if (have_hot) {
    if (!this->alarm_ && hot >= this->config_.alarm_c) this->alarm_ = true;
    else if (this->alarm_ && hot < this->config_.alarm_c - kAireAlarmReleaseC) this->alarm_ = false;
  }
  const float floor_c = aire_setpoint_range(in.device_min_c, in.device_max_c, in.device_step_c).min_c;

  // Emergencia: entra con la media sostenida en emergency_c; mientras dura, la consigna queda en el piso.
  if (!this->emergency_ && have_hot && hot >= this->config_.emergency_c) {
    this->emergency_ = true;
    this->reset_response_();
    if (in.have_setpoint && (manual || in.setpoint_c > floor_c + 0.01f)) this->before_emergency_c_ = in.setpoint_c;
    // Si saltó en el mismo tick del cambio de franja, la consigna que informa el nodo es la de la anterior.
    this->before_emergency_franja_ =
        franja_changed && previous_franja != AireFranja::UNKNOWN ? previous_franja : this->franja_;
    const std::string text = "Emergencia: el canopy promedió " + grados(hot) + " en " +
                             std::to_string(this->config_.emergency_min) + " min. Se pidió Frío con consigna de " +
                             grados(floor_c) + (in.can_send_on ? " y se reenvió ON." : ".");
    this->why_ = AireWhy::EMERGENCY;
    this->last_text_ = text;
    this->want_(floor_c, AireWhy::EMERGENCY, text, in, out);
    if (!out.set) out.text = text;
    out.send_on = in.can_send_on;
    this->last_resend_ms_ = now;
    this->resent_once_ = true;
    return out;
  }
  if (this->emergency_) {
    if (have_hot && hot < this->config_.emergency_c - kAireEmergencyReleaseC) {
      this->emergency_ = false;
      this->last_change_ms_ = now;
      const float fixed = this->fixed(this->franja_);
      // La consigna de entrada sólo sirve de referencia en su franja: la de día no dice nada de la noche.
      const bool crossed = this->before_emergency_franja_ != AireFranja::UNKNOWN &&
                           this->before_emergency_franja_ != this->franja_;
      float next = NAN;
      std::string text = "Pasó la emergencia (canopy " + grados(hot) + "): ";
      if (manual) {
        next = this->before_emergency_c_;
        text += std::isfinite(next) ? "consigna manual previa de " + grados(next) + "."
                                    : "queda la consigna del nodo, sin una consigna previa conocida.";
      } else if (std::isfinite(fixed)) {
        next = this->clamp_(fixed, in);
        text += "consigna " + grados(next) + ", la fija " + franja_phrase(this->franja_) + ".";
      } else if (!crossed && std::isfinite(this->before_emergency_c_)) {
        next = this->clamp_(std::min(this->before_emergency_c_, this->config_.max_c) - 1.0f, in);
        if (this->franja_ == AireFranja::DAY) this->best_day_c_ = next;
        if (this->franja_ == AireFranja::NIGHT) this->best_night_c_ = next;
        text += "consigna " + grados(next) + ", un grado menos que al entrar. Queda como la mejor " +
                franja_phrase(this->franja_) + ".";
      } else if (std::isfinite(this->best(this->franja_))) {
        next = this->clamp_(this->best(this->franja_), in);
        text += "consigna " + grados(next) + ", la mejor conocida " + franja_phrase(this->franja_) + ".";
      } else if (std::isfinite(this->before_emergency_c_)) {
        // Sin nada aprendido en esta franja: acompaña al objetivo sólo hacia abajo, que viene de una emergencia.
        const float moved = std::round(this->target_(this->franja_) - this->target_(this->before_emergency_franja_));
        next = this->clamp_(std::min(this->before_emergency_c_, this->config_.max_c) - 1.0f +
                                (std::isfinite(moved) ? std::min(moved, 0.0f) : 0.0f), in);
        text += "consigna " + grados(next) + ", desde la que tenía al entrar.";
      } else {
        text += "la consigna sigue en " + grados(floor_c) + " y el control la sube gradualmente.";
      }
      this->before_emergency_c_ = NAN;
      this->why_ = AireWhy::EMERGENCY_EXIT;
      this->last_text_ = text;
      this->want_(next, AireWhy::EMERGENCY_EXIT, text, in, out);
      if (!out.set) out.text = text;
      return out;
    }
    if (in.have_setpoint && in.setpoint_c > floor_c + 0.01f)
      this->want_(floor_c, AireWhy::EMERGENCY, this->last_text_, in, out);
    if (in.can_send_on && (!this->resent_once_ || (in.observed_off && now - this->last_resend_ms_ >= kAireRetryMs))) {
      out.send_on = true;
      this->resent_once_ = true;
      this->last_resend_ms_ = now;
    }
    return out;
  }

  // Reenvío de ON: el aire arranca en auto 24 cuando le vuelve la corriente.
  if (in.can_send_on && (!this->resent_once_ || now - this->last_resend_ms_ >= kAireResendMs)) {
    out.send_on = true;
    this->resent_once_ = true;
    this->last_resend_ms_ = now;
  }
  if (no_canopy) {
    this->hold_without_canopy_(in, previous_idle, out);
    return out;
  }
  if (manual || !in.have_setpoint) return out;
  const float fixed = this->fixed(this->franja_);
  if (franja_changed || pause_done || (this->restore_pending_ && in.epoch_s > 0)) {
    this->last_change_ms_ = now;
    // Tras un reinicio no «pasó» de franja: retoma lo aprendido antes.
    const bool restoring = this->restore_pending_ && in.epoch_s > 0;
    if (in.epoch_s > 0 && this->franja_ != AireFranja::UNKNOWN) this->restore_pending_ = false;
    const bool day = this->franja_ == AireFranja::DAY;
    const bool same_franja = pause_done && paused_franja == this->franja_;
    const std::string pasa = restoring     ? "Retoma tras el reinicio"
                             : same_franja ? "Vuelve tras " + std::to_string(paused_min) + " min sin manejar el aire"
                             : day         ? "Pasó a día"
                                           : "Pasó a noche";
    if (std::isfinite(fixed)) {
      const float next = this->clamp_(fixed, in);
      this->want_(next, AireWhy::FIXED,
                  pasa + ": consigna " + grados(next) + ", la fija " +
                      franja_phrase(this->franja_) + ".",
                  in, out);
    } else if (resume && !restoring) {
      const float next = this->clamp_(this->resume_c_, in);
      this->want_(next, AireWhy::FRANJA,
                  "Retoma tras " + std::to_string(paused_min) + " min sin manejar el aire: consigna " +
                      grados(next) + ", la que tenía.",
                  in, out);
    } else {
      // Tras una pausa, la franja anterior es la del comienzo de la pausa (idle la borra).
      const AireFranja before = previous_franja != AireFranja::UNKNOWN ? previous_franja : paused_franja;
      // Al retomar tras una pausa o un reinicio la ventana no cuenta lo que pasó con la consigna de ahora.
      const bool vpd_care = franja_changed && previous_franja != AireFranja::UNKNOWN && !pause_done && !restoring &&
                            this->vpd_care_ready_(in);
      this->enter_franja_(in, restoring ? AireFranja::UNKNOWN : before, pasa, vpd_care, out);
    }
    return out;
  }
  if (std::isfinite(fixed)) {
    const float next = this->clamp_(fixed, in);
    this->want_(next, AireWhy::FIXED, "Consigna fija " + std::string(franja_phrase(this->franja_)) + ": " +
                                          grados(next) + ".",
                in, out);
    return out;
  }
  if (this->config_.mode == AireMode::FIXED) return out;  // sin fija para esta franja: no se inventa una
  // Fijas, emergencia y retornos a una consigna ya aprendida no dependen de la media perturbada.
  if (!this->control_sample_allowed_) return out;
  float mean = in.have_temp ? this->window_mean(now) : NAN;
  const float routine_floor_c = this->clamp_(this->config_.min_c, in);
  if (this->hold_for_response_(in, in.door_open ? NAN : mean, routine_floor_c)) {
    this->idle_ = AireIdle::NO_RESPONSE;
    this->why_ = AireWhy::NO_RESPONSE;
    const float canopy = std::isfinite(mean) ? mean : this->response_hold_c_;
    const bool at_floor = !this->response_lowered_ && std::fabs(in.setpoint_c - routine_floor_c) < 0.01f;
    this->last_text_ =
        at_floor ? at_floor_text(in.setpoint_c, canopy, in.target_c) : no_response_text(canopy, in.outlet_c);
    if (previous_idle != this->idle_) out.text = this->last_text_;
    return out;
  }
  const float limited = this->clamp_(in.setpoint_c, in);
  if (std::fabs(limited - in.setpoint_c) >= 0.01f) {
    this->last_change_ms_ = now;
    this->want_(limited, AireWhy::LIMIT,
                "La consigna " + grados(in.setpoint_c) + " estaba fuera de los límites: queda en " + grados(limited) +
                    ".",
                in, out);
    return out;
  }

  // Control integral lento.
  if (this->franja_ == AireFranja::UNKNOWN || !std::isfinite(in.target_c)) {
    this->reset_reprobe_();
    return out;
  }
  if (now - this->last_change_ms_ < this->config_.step_min * 60000U) return out;
  const AireWhy previous_hold = this->release_vpd_hold_();
  if (!std::isfinite(mean)) {
    this->reset_reprobe_();
    return out;
  }
  this->last_change_ms_ = now;
  uint32_t minutes = this->config_.window_min;
  bool vpd_care = this->vpd_care_ready_(in);
  if (vpd_care) {
    float cycles_mean = mean;
    const uint32_t cycles_min = this->dehu_cycles_min_(now);
    const bool cycles = cycles_min > 0 && this->mean_(now, cycles_min, true, 0.6f, cycles_mean);
    vpd_care = std::fabs(cycles_mean - in.target_c) <= this->config_.healthy_c;
    if (vpd_care && cycles) {
      mean = cycles_mean;
      minutes = cycles_min;
    }
  }
  const float err = mean - in.target_c;
  // Comparar la deriva contra el registro anterior, antes de mezclarlo con esta revisión.
  const bool stable = now - this->stable_since_ms_ >= this->config_.step_min * kMinuteMs;
  // La media entera debe empezar después de la espera, incluso si la consigna no cambió con la franja.
  // No se filtran buckets: esas muestras siguen sirviendo al control y a la emergencia.
  const bool clean_franja = this->config_.franja_settle_min == 0 ||
      now - this->franja_since_ms_ >= (this->config_.franja_settle_min + minutes) * kMinuteMs;
  const bool can_learn = stable && clean_franja;
  const float previous_error = can_learn ? this->learned_error_(in.setpoint_c) : NAN;
  if (can_learn) this->learn_error_(in.setpoint_c, err, in.target_c, in.epoch_s);
  const std::string head = "Canopy " + grados(mean) + " de media en " + std::to_string(minutes) +
                           " min contra " + grados(in.target_c);
  if (std::fabs(err) <= this->config_.band_c) {
    this->reset_reprobe_();
    this->last_text_ = head + ": en banda con consigna " + grados(in.setpoint_c) + ".";
    return out;
  }
  const float step = std::min(std::max(1.0f, std::round(std::fabs(err))), std::max(1.0f, this->config_.step_max_c));
  const float next = this->clamp_(err > 0.0f ? in.setpoint_c - step : in.setpoint_c + step, in);
  if (std::fabs(next - in.setpoint_c) < 0.01f) {
    this->reset_reprobe_();
    this->last_text_ = head + ", pero la consigna ya está en " + std::string(err > 0.0f ? "el piso" : "el tope") +
                       " (" + grados(in.setpoint_c) + ").";
    return out;
  }
  if (vpd_care && this->hold_for_vpd_(in, minutes, next, head, previous_hold, out)) return out;
  const float neighbor_error = this->learned_error_(next);
  bool reprobe = false;
  // La tolerancia sólo cubre el redondeo de float al comparar una mejora de exactamente 0,2 °C.
  if (std::isfinite(neighbor_error) && std::fabs(err) - std::fabs(neighbor_error) < kLearnImprovementC - 0.0001f) {
    const float drift = err > 0.0f ? err - previous_error : previous_error - err;
    if (!std::isfinite(previous_error) || drift <= kReprobeDriftC) this->reset_reprobe_();
    else {
      if (!std::isfinite(this->reprobe_neighbor_c_) || std::fabs(this->reprobe_neighbor_c_ - next) >= 0.01f)
        this->reprobe_count_ = 0;
      this->reprobe_neighbor_c_ = next;
      this->reprobe_count_++;
    }
    if (this->reprobe_count_ < 2) {
      this->last_text_ = head + ": mantengo " + grados(in.setpoint_c) +
                         "; el vecino no mejora lo suficiente: con " + grados(next) + " dio " +
                         grados(in.target_c + neighbor_error) + ".";
      return out;
    }
    auto &entries = this->learned_errors_;
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const LearnedError &e) {
      return e.franja == this->franja_ && std::fabs(e.setpoint_c - next) < 0.01f;
    }), entries.end());
    this->learning_dirty_ = true;
    this->update_best_();
    reprobe = true;
  }
  this->reset_reprobe_();
  this->want_(next, AireWhy::CONTROL, head + (reprobe ? ": nueva prueba; consigna de " : ": consigna de ") +
                                        grados(in.setpoint_c) + " a " + grados(next) + ".",
              in, out);
  return out;
}

}  // namespace cp
