#pragma once
#include <cstddef>
#include <cstdio>
#include <cstdint>
#define IRAM_ATTR
namespace esphome {
inline uint32_t fake_ms = 0;
inline uint32_t millis() { return fake_ms; }
namespace gpio { enum Flags { FLAG_INPUT = 1, FLAG_OUTPUT = 2 }; constexpr int INTERRUPT_FALLING_EDGE = 0; }
class GPIOPin {
 public:
  virtual ~GPIOPin() = default;
  virtual void setup() = 0;
  virtual void pin_mode(gpio::Flags) = 0;
  virtual bool digital_read() = 0;
  virtual void digital_write(bool) = 0;
  virtual size_t dump_summary(char *, size_t) const = 0;
  virtual gpio::Flags get_flags() const = 0;
};
class InternalGPIOPin {
 public:
  void setup() {}
  bool digital_read() { return true; }
  template<class T> void attach_interrupt(void (*)(T *), T *, int) {}
};
template<class... Args> size_t buf_append_printf(char *buf, size_t len, size_t, const char *fmt, Args... args) {
  return std::snprintf(buf, len, fmt, args...);
}
}
