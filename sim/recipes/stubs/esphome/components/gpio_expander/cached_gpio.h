#pragma once
#include <cstdint>
// Only the base interface is mocked; setup/register/pin writes use the real component .cpp.
namespace esphome::gpio_expander {
template<class T, uint16_t N> class CachedGpioExpander {
 public:
  bool digital_read(uint8_t pin) { return digital_read_hw(pin) && digital_read_cache(pin); }
  void digital_write(uint8_t pin, bool value) { digital_write_hw(pin, value); }
 protected:
  virtual bool digital_read_hw(uint8_t) = 0;
  virtual bool digital_read_cache(uint8_t) = 0;
  virtual void digital_write_hw(uint8_t, bool) = 0;
  void reset_pin_cache_() {}
  void set_invalidate_on_read_(bool) {}
};
}
