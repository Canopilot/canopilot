// Observación opcional del host: reloj monotónico REAL, nunca el reloj acelerado del control.
// Se captura bajo el mutex del Master y se escribe DESPUÉS de soltarlo. No cambia sus dueños ni plazos.
#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <string>

namespace pc {
struct TimingSample {
  const char *event;
  int64_t start_us{0}, acquired_us{0}, end_us{0}, interval_us{0};
  uint32_t tick_ms{0};
};

class HostTiming {
 public:
  explicit HostTiming(const std::string &path) : enabled_(!path.empty()) {
    if (!enabled_) return;
    file_.open(path, std::ios::out | std::ios::trunc);
    file_ << "event,start_us,acquired_us,end_us,interval_us,tick_ms\n";
    file_.flush();
  }
  bool enabled() const { return enabled_; }
  bool good() const { return !enabled_ || static_cast<bool>(file_); }
  int64_t now_us() const {
    if (!enabled_) return 0;
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - origin_).count();
  }
  void write(const TimingSample &s) {
    if (!enabled_) return;
    // Este mutex protege sólo el archivo de diagnóstico. Ningún llamador conserva el del Master.
    std::lock_guard<std::mutex> lock(file_mutex_);
    file_ << s.event << ',' << s.start_us << ',' << s.acquired_us << ',' << s.end_us << ','
          << s.interval_us << ',' << s.tick_ms << '\n';
    file_.flush();
    if (!file_ && !failed_) {
      failed_ = true;
      std::fprintf(stderr, "--timing: falló la escritura del diagnóstico\n");
    }
  }
 private:
  using Clock = std::chrono::steady_clock;
  const Clock::time_point origin_{Clock::now()};
  const bool enabled_;
  std::ofstream file_;
  std::mutex file_mutex_;
  bool failed_{false};
};
}  // namespace pc
