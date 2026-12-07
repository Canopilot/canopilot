#pragma once
#include <cstdint>
namespace esphome {
namespace setup_priority { constexpr float IO = 900.0f; }
class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
  virtual float get_setup_priority() const { return 0; }
  void mark_failed() { failed_ = true; }
  bool is_failed() const { return failed_; }
  void status_set_warning() { warning_ = true; }
  void status_clear_warning() { warning_ = false; }
  bool status_has_warning() const { return warning_; }
  bool status_has_error() const { return failed_; }
  void disable_loop() {}
  void enable_loop() {}
  void enable_loop_soon_any_context() {}
 private:
  bool failed_ = false, warning_ = false;
};
}
