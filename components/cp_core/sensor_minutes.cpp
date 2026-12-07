#include "sensor_minutes.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include "signal_table.h"

namespace cp {
namespace {
LogRecord record_at(const WallTime &wall, uint32_t now_ms) {
  LogRecord r; r.time_valid = wall.valid; r.epoch_s = wall.valid ? wall.epoch_s : 0;
  r.day = wall.day; r.sec_of_day = wall.sec_of_day; r.ms = now_ms; return r;
}
}

bool SensorMinutes::last_valid(const std::string &key, float &value, uint32_t &at_ms) const {
  const auto it = this->sensors_.find(key);
  if (it == this->sensors_.end() || !std::isfinite(it->second.last_valid_value)) return false;
  value = it->second.last_valid_value;
  at_ms = it->second.last_valid_ms;
  return true;
}

void SensorMinutes::set_binary(const std::string &key, bool binary) {
  if (binary)
    this->binary_.insert(key);
  else
    this->binary_.erase(key);
}

void SensorMinutes::flush_(const std::string &key, Sensor &s, const WallTime &wall, uint32_t now_ms,
                           const Append &append) {
  if (s.minute.n == 0) return;
  const bool changed_minute = s.minute.time_valid != wall.valid || (s.minute.time_valid && wall.valid &&
      s.minute.epoch_s != wall.epoch_s - wall.sec_of_day % 60);
  if (!changed_minute && (wall.valid || ms_since(s.start_ms, now_ms) < kSensorLogEveryMs)) return;
  char buf[32]; std::snprintf(buf, sizeof(buf), "%.7g", s.sum / s.minute.n);
  s.minute.value = buf;
  if (this->binary_.count(key)) s.minute.cause = "binary";
  append(s.minute);
  s.minute = LogRecord{}; s.sum = 0;
}

void SensorMinutes::expire_(const std::string &key, Sensor &s, const WallTime &wall, uint32_t now_ms,
                            const Append &append) {
  if (!s.received || s.gap || this->binary_.count(key) || ms_since(s.last_ms, now_ms) <= this->max_age_ms_) return;
  s.gap = true; s.cause = "expired";
  auto r = record_at(wall, now_ms); r.id = "sensor:" + key; r.value = "gap"; r.cause = s.cause; append(r);
}

void SensorMinutes::receive(const std::string &key, float value, const WallTime &wall, uint32_t now_ms,
                            const Append &append, const std::string &invalid_cause) {
  auto &s = this->sensors_[key];
  this->flush_(key, s, wall, now_ms, append);
  this->expire_(key, s, wall, now_ms, append); // una recepción entre ticks no borra el silencio previo
  const bool finite = std::isfinite(value);
  if (!finite && !s.gap) {
    s.gap = true; s.cause = invalid_cause;
    auto r = record_at(wall, now_ms); r.id = "sensor:" + key; r.value = "gap"; r.cause = s.cause; append(r);
  } else if (finite && s.gap) {
    auto r = record_at(wall, now_ms); r.id = "sensor:" + key; r.value = "recovered"; r.cause = s.cause; append(r);
    s.gap = false; s.cause.clear();
  }
  s.received = true; s.last_ms = now_ms;
  if (!finite) return;
  s.last_valid_value = value;
  s.last_valid_ms = now_ms;
  if (s.minute.n == 0) {
    s.minute = record_at(wall, now_ms); s.minute.kind = LogKind::SENSOR; s.minute.id = key;
    s.minute.aggregate = true; s.minute.min = value; s.minute.max = value;
    s.start_ms = now_ms;
    if (wall.valid) {
      const int remainder = wall.sec_of_day % 60;
      s.minute.sec_of_day -= remainder; s.minute.epoch_s -= remainder;
      s.start_ms -= static_cast<uint32_t>(remainder) * 1000U;
    }
  }
  s.sum += value; ++s.minute.n;
  s.minute.min = std::min(s.minute.min, value); s.minute.max = std::max(s.minute.max, value);
}

void SensorMinutes::tick(const WallTime &wall, uint32_t now_ms, const Append &append) {
  for (auto &kv : this->sensors_) {
    this->flush_(kv.first, kv.second, wall, now_ms, append);
    this->expire_(kv.first, kv.second, wall, now_ms, append);
  }
}
}  // namespace cp
