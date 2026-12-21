#include "co2_usage.h"

#include <algorithm>
#include <cmath>

#include "clock.h"

namespace cp {

namespace {
// Un tick que tarda más que esto (el master colgado) no se cuenta entero.
constexpr double kMaxStepS = 10.0;
constexpr size_t kKeepDays = 60;
}  // namespace

void Co2Usage::step(uint32_t now_ms, bool valve_open, int32_t day, bool day_valid) {
  // Sin gas (nunca abrió ni hay tubo) no se cuenta ni se guarda nada.
  if (this->have_last_ && (this->last_open_ || this->tube_.active || !this->days_.empty())) {
    const double dt = std::min(kMaxStepS, static_cast<double>(ms_since(this->last_ms_, now_ms)) / 1000.0);
    if (this->last_open_ && this->tube_.active) this->tube_.valve_s += dt;
    if (day_valid) {
      Day &d = this->days_[day];
      d.seen_s += dt;
      if (this->last_open_) d.valve_s += dt;
      while (this->days_.size() > kKeepDays && this->days_.begin()->first != day) this->days_.erase(this->days_.begin());
      this->seen_saved_s_ += dt;
    }
    // Con la válvula cerrada alcanza con guardar cada hora.
    if (this->last_open_ || this->seen_saved_s_ >= 3600.0) this->dirty_ = true;
  }
  this->have_last_ = true;
  this->last_open_ = valve_open;
  this->last_ms_ = now_ms;
}

void Co2Usage::new_tube(int64_t epoch_s, int32_t day, float weight_kg, float content_kg) {
  this->tube_ = Co2Tube{true, epoch_s, day, weight_kg > 0.0f ? weight_kg : 0.0f, content_kg > 0.0f ? content_kg : 0.0f, 0.0};
  this->dirty_ = true;
}

double Co2Usage::day_valve_s(int32_t day) const {
  const auto it = this->days_.find(day);
  return it == this->days_.end() ? 0.0 : it->second.valve_s;
}

double Co2Usage::tube_days_left(int32_t today, float flow_l_min) const {
  if (!this->tube_.active || !(this->tube_.content_kg > 0.0f) || !(flow_l_min > 0.0f)) return NAN;
  int full = 0;  // días enteros mirados, desde el siguiente al que se puso
  double seconds = 0.0, seen = 0.0;
  for (const auto &d : this->days_) {
    if (d.first <= this->tube_.since_day || d.first >= today || d.second.seen_s < kDayMinSeenS) continue;
    full++;
    seconds += d.second.valve_s;
    seen += d.second.seen_s;
  }
  if (full < kTubeMinDays) return NAN;
  const double per_day_kg = seconds / seen * 86400.0 * flow_l_min / 60.0 * kCo2KgPerLiter;
  if (!(per_day_kg > 0.0)) return NAN;
  const double used_kg = this->tube_.valve_s * flow_l_min / 60.0 * kCo2KgPerLiter;
  return std::max(0.0, this->tube_.content_kg - used_kg) / per_day_kg;
}

void Co2Usage::write(JsonObject root) const {
  root["v"] = 1;
  if (this->tube_.active) {
    JsonObject t = root["tube"].to<JsonObject>();
    t["epoch"] = this->tube_.since_epoch;
    t["day"] = this->tube_.since_day;
    t["weight_kg"] = this->tube_.weight_kg;
    t["content_kg"] = this->tube_.content_kg;
    t["valve_s"] = this->tube_.valve_s;
  }
  JsonArray days = root["days"].to<JsonArray>();
  for (const auto &entry : this->days_) {
    JsonArray d = days.add<JsonArray>();
    d.add(entry.first);
    d.add(std::round(entry.second.valve_s));
    d.add(std::round(entry.second.seen_s));
  }
}

bool Co2Usage::read(JsonObjectConst root) {
  if (root["v"].as<int>() != 1) return false;
  Co2Usage next;
  JsonObjectConst t = root["tube"];
  if (!t.isNull()) {
    next.tube_.active = true;
    next.tube_.since_epoch = t["epoch"].as<int64_t>();
    next.tube_.since_day = t["day"].as<int32_t>();
    next.tube_.weight_kg = std::max(0.0f, t["weight_kg"].as<float>());
    next.tube_.content_kg = std::max(0.0f, t["content_kg"].as<float>());
    next.tube_.valve_s = std::max(0.0, t["valve_s"].as<double>());
  }
  for (JsonArrayConst d : root["days"].as<JsonArrayConst>())
    if (d.size() == 3) next.days_[d[0].as<int32_t>()] = Day{std::max(0.0, d[1].as<double>()), std::max(0.0, d[2].as<double>())};
  *this = std::move(next);
  return true;
}

}  // namespace cp
