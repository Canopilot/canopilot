#pragma once
#include "probe.h"
#include "dht_frame.h"
#include "presence.h"
#include "co2_probe.h"
#include "co2_alarm.h"
#include "co2_calib.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/button/button.h"
#include "esphome/components/output/binary_output.h"
#include "esphome/components/sensor/filter.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/hal.h"
#include "esphome/components/aht10/aht10.h"
#include "esphome/components/mhz19/mhz19.h"
#include "esphome/components/scd30/scd30.h"
#include "esphome/components/scd4x/scd4x.h"
#include "esphome/components/senseair/senseair.h"
#include "esphome/components/uart/uart_component.h"
#include <vector>

namespace esphome::cp_clima {
class AdaptiveDht : public PollingComponent {
 public:
  void set_pin(InternalGPIOPin *pin) { pin_ = pin; isr_pin_ = pin->to_isr(); }
  void set_temperature_sensor(sensor::Sensor *sensor) { temperature_ = sensor; }
  void set_humidity_sensor(sensor::Sensor *sensor) { humidity_ = sensor; }
  void setup() override;
  void update() override;
 protected:
  bool read_frame_(uint8_t data[5]);
  InternalGPIOPin *pin_{nullptr};
  ISRInternalGPIOPin isr_pin_;
  sensor::Sensor *temperature_{nullptr}, *humidity_{nullptr};
  uint8_t start_ms_{2};
};
// Metadata and capacity are generated at compile time; only a real first sample
// adds the entity to App. No runtime internal-flag changes or sensor-list erasure.
class PresentFilter : public sensor::Filter {
 public:
  PresentFilter(sensor::Sensor *sensor, uint32_t ttl) : sensor_(sensor), presence_(ttl) {}
  optional<float> new_value(float value) override;
  void expire(uint32_t now);
 protected:
  sensor::Sensor *sensor_;
  clima::Presence presence_;
};

// Botón "Calibrar CO2" (config): no calibra solo, delega en Clima::calibrate_co2.
class Clima;
class CalibButton : public button::Button {
 public:
  void set_parent(Clima *parent) { parent_ = parent; }
 protected:
  void press_action() override;
  Clima *parent_{nullptr};
};

class Clima : public Component, public clima::Bus {
 public:
  void set_bus(i2c::I2CBus *bus) { bus_ = bus; }
  void set_uart(uart::UARTComponent *uart) { uart_ = uart; }
  void add_candidate(Component *driver, uint8_t address, clima::Family family) {
    candidates_.push_back({driver,address,family});
  }
  void add_candidate(Component *driver, uint8_t address, co2::Family family) {
    co2_candidates_.push_back({driver,address,family});
  }
  void add_uart_candidate(Component *driver, co2::Family family) {
    uart_candidates_.push_back({driver,family});
  }
  void set_aht(aht10::AHT10Component *aht) { aht_ = aht; }
  void set_s8(senseair::SenseAirComponent *s8) { s8_ = s8; }
  void add_filter(PresentFilter *filter) { filters_.push_back(filter); }
  void set_co2_alarm(binary_sensor::BinarySensor *alarm) { co2_alarm_ = alarm; }
  void set_buzzer(output::BinaryOutput *buzzer) { buzzer_ = buzzer; }
  void add_co2_sensor(sensor::Sensor *sensor) { co2_sensors_.push_back(sensor); }
  // Slot de calibración: el driver de CO2 (para detectar su probe) y su sensor de CO2 (alimenta el gate).
  void add_calib_slot(Component *driver, const char *name, co2::Family family, sensor::Sensor *sensor) {
    calib_slots_.push_back({driver, name, family, sensor});
  }
  void set_scd4x(scd4x::SCD4XComponent *comp) { scd4x_ = comp; }
  void set_scd30(scd30::SCD30Component *comp) { scd30_ = comp; }
  void set_mhz19(mhz19::MHZ19Component *comp) { mhz19_ = comp; }
  void set_calib_button(CalibButton *btn) { calib_button_ = btn; btn->set_parent(this); }
  void set_calib_text(text_sensor::TextSensor *txt) { calib_text_ = txt; }
  void calibrate_co2();
  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::BUS - 1.0f; }
  bool write(uint8_t address, const uint8_t *data, size_t size) override;
  bool read(uint8_t address, uint8_t *data, size_t size) override;
  void wait(uint32_t ms) override;
 protected:
  struct Candidate { Component *driver; uint8_t address; clima::Family family; };
  struct Co2Candidate { Component *driver; uint8_t address; co2::Family family; };
  struct UartCandidate { Component *driver; co2::Family family; };
  // Un slot por driver de CO2: su gate de estabilidad, su estado y su preferencia NVS (cp_co2_calib_<slot>).
  struct CalibSlot {
    Component *driver;
    const char *name;
    co2::Family family;
    sensor::Sensor *sensor;
    bool detected{false};
    co2::CalibGate gate{};
    co2::CalibState state{co2::CalibState::kSinCalibrar};
    ESPPreferenceObject pref;
  };
  i2c::I2CBus *bus_{nullptr};
  uart::UARTComponent *uart_{nullptr};
  aht10::AHT10Component *aht_{nullptr};
  senseair::SenseAirComponent *s8_{nullptr};
  std::vector<Candidate> candidates_;
  std::vector<Co2Candidate> co2_candidates_;
  std::vector<UartCandidate> uart_candidates_;
  std::vector<PresentFilter *> filters_;
  uint8_t detected_{0};
  void evaluate_co2_alarm_();
  binary_sensor::BinarySensor *co2_alarm_{nullptr};
  output::BinaryOutput *buzzer_{nullptr};
  std::vector<sensor::Sensor *> co2_sensors_;
  bool co2_present_{false};
  bool co2_alarm_state_{false};
  scd4x::SCD4XComponent *scd4x_{nullptr};
  scd30::SCD30Component *scd30_{nullptr};
  mhz19::MHZ19Component *mhz19_{nullptr};
  std::vector<CalibSlot> calib_slots_;
  CalibButton *calib_button_{nullptr};
  text_sensor::TextSensor *calib_text_{nullptr};
  void mark_calib_detected_(Component *driver);
  void finish_calibration_check_(size_t index);
  void publish_calibration_();
};
}  // namespace esphome::cp_clima
