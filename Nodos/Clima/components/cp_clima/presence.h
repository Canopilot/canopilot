#pragma once
#include <cmath>
#include <cstdint>

namespace clima {
// Used by the real publication filter and the host lifecycle tests.
struct Presence {
  explicit Presence(uint32_t ttl) : ttl_ms(ttl) {}
  bool accept(float value,uint32_t now) {
    if (std::isfinite(value)) { seen=true; missing=false; last_good=now; return true; }
    if (!seen) return false;
    missing=true;
    return true;
  }
  bool expire(uint32_t now) {
    if (seen && !missing && now-last_good>=ttl_ms) { missing=true; return true; }
    return false;
  }
  uint32_t ttl_ms,last_good{0};
  bool seen{false},missing{false};
};
}  // namespace clima
