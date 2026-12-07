#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include "clock.h"
#include "datalog.h"
#include "profile.h"

namespace pc {
struct SimClock {
  double speed{1.0};
  std::chrono::steady_clock::time_point start{std::chrono::steady_clock::now()};
  double epoch_at_start{system_epoch()};
  double offset_s{0};  // lo que ajusta POST /cp/api/time si el reloj no es válido
  bool valid{true};

  static double system_epoch() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
  }
  double elapsed_s() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - this->start).count() * this->speed;
  }
  uint32_t millis() const { return static_cast<uint32_t>(static_cast<uint64_t>(this->elapsed_s() * 1000.0)); }
  // Época con fracción de segundo. A x1 es el reloj del sistema, que Windows sincroniza: el master corre
  // meses y el steady_clock se aleja de la hora real (y la hora de SNTP tiene que ir en fase con el segundo).
  double epoch_now() const {
    return (this->speed == 1.0 ? system_epoch() : this->epoch_at_start + this->elapsed_s()) + this->offset_s;
  }
  // Catch-up ticks must carry their own wall time, including across local midnight.
  cp::WallTime at_tick(uint32_t tick_ms, uint32_t sampled_ms, double sampled_epoch = NAN) const {
    const double epoch = std::isfinite(sampled_epoch) ? sampled_epoch : this->epoch_now();
    return wall_at(epoch - static_cast<double>(sampled_ms - tick_ms) / 1000.0);
  }
  static int poll_pause_ms(double speed) {
    return std::max(1, std::min(50, static_cast<int>(1000.0 / std::max(1.0, speed))));
  }
  cp::WallTime now() const { return wall_at(this->epoch_now()); }
  cp::WallTime wall_at(double epoch_s) const {
    cp::WallTime w;
    if (!this->valid)
      return w;
    const int64_t epoch = static_cast<int64_t>(std::floor(epoch_s));
    const std::time_t t = static_cast<std::time_t>(epoch);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    w.valid = true;
    w.epoch_s = epoch;
    w.sec_of_day = local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
    w.day = cp::days_from_civil(local.tm_year + 1900, static_cast<uint32_t>(local.tm_mon + 1),
                                static_cast<uint32_t>(local.tm_mday));
    return w;
  }
};

}  // namespace pc
