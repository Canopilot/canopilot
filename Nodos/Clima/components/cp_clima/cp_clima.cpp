#include "cp_clima.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/helpers.h"
#include <cmath>

namespace esphome::cp_clima {
static const char *const TAG = "cp_clima";
static constexpr uint32_t kCalibCheckTimerBase = 0xC02CA100u;
void AdaptiveDht::setup() {
  pin_->setup();
  pin_->pin_mode(gpio::FLAG_INPUT | gpio::FLAG_OUTPUT | gpio::FLAG_OPEN_DRAIN | gpio::FLAG_PULLUP);
  pin_->digital_write(true);
}
bool AdaptiveDht::read_frame_(uint8_t data[5]) {
  // Try the DHT22 start pulse first, then DHT11 after a failed sample.
  // Decode the actual frame independently of the pulse used. Only the response
  // is timing-critical. Pulse acquisition follows ESPHome's DHT driver.
  isr_pin_.digital_write(false);
  delay(start_ms_);
  InterruptLock lock;
  isr_pin_.digital_write(true);
  delayMicroseconds(70);
  for (int bit = -1; bit < 40; ++bit) {
    uint32_t start = micros();
    while (!isr_pin_.digital_read())
      if (micros() - start > 100) return false;
    start = micros();
    uint32_t end = start;
    while (isr_pin_.digital_read()) {
      end = micros();
      if (end - start > 100) return false;
    }
    if (bit >= 0 && end - start >= 40)
      data[bit / 8] |= 1 << (7 - bit % 8);
  }
  return true;
}
void AdaptiveDht::update() {
  uint8_t data[5]{};
  if (!read_frame_(data)) { start_ms_ = start_ms_ == 2 ? 20 : 2; return; }
  const auto reading = clima::decode_dht(data);
  if (reading.model == clima::DhtModel::NONE) { start_ms_ = start_ms_ == 2 ? 20 : 2; return; }
  start_ms_ = reading.model == clima::DhtModel::DHT11 ? 20 : 2;
  if (temperature_ != nullptr) temperature_->publish_state(reading.temperature);
  if (humidity_ != nullptr) humidity_->publish_state(reading.humidity);
}
optional<float> PresentFilter::new_value(float value) {
  const bool was_seen = presence_.seen;
  if (!presence_.accept(value,millis())) return {};
  if (std::isfinite(value)) {
    if (!was_seen) {
      App.register_sensor(sensor_);
      ESP_LOGI(TAG,"Detectado: %s",sensor_->get_name().c_str());
    }
    return value;
  }
  return NAN;
}
void PresentFilter::expire(uint32_t now) {
  if (presence_.expire(now)) sensor_->publish_state(NAN);
}
bool Clima::write(uint8_t address, const uint8_t *data, size_t size) {
  return bus_->write(address,data,size) == i2c::ERROR_OK;
}
bool Clima::read(uint8_t address, uint8_t *data, size_t size) {
  return bus_->read(address,data,size) == i2c::ERROR_OK;
}
void Clima::wait(uint32_t ms) { delay(ms); App.feed_wdt(); }

namespace {
// co2::Serial sobre la UART de ESPHome: read junta bytes hasta size o timeout_ms; flush descarta lo que llegó.
class UartPort : public co2::Serial {
 public:
  explicit UartPort(uart::UARTComponent *uart) : uart_(uart) {}
  void write(const uint8_t *data, size_t size) override { uart_->write_array(data, size); }
  size_t read(uint8_t *data, size_t size, uint32_t timeout_ms) override {
    size_t n = 0;
    const uint32_t start = millis();
    while (n < size && millis() - start < timeout_ms) {
      if (uart_->available() && uart_->read_byte(&data[n])) ++n;
      else delay(1);
    }
    return n;
  }
  void flush() override {
    uart_->flush();
    uint8_t discard{0};
    while (uart_->available() && uart_->read_byte(&discard)) {}
  }
  void wait(uint32_t ms) override { delay(ms); App.feed_wdt(); }

 protected:
  uart::UARTComponent *uart_;
};
}  // namespace
void Clima::setup() {
  // Before any sensor setup: one probe per address and one driver per device.
  wait(100);  // Allow the sensor rail to settle after power-on.
  clima::Family found[128]{};
  bool probed[128]{};
  for (const auto &candidate : candidates_) {
    const uint8_t address = candidate.address;
    if (!probed[address]) {
      found[address] = clima::detect(*this,address);
      probed[address] = true;
      if (found[address] != clima::Family::NONE) {
        ++detected_;
        ESP_LOGI(TAG,"I2C 0x%02X: protocolo %u",address,static_cast<unsigned>(found[address]));
      }
    }
    const bool aht = candidate.family == clima::Family::AHT10 && found[address] == clima::Family::AHT20;
    if (found[address] != candidate.family && !aht) {
      // Skips both setup and polling without making an empty connector an error.
      candidate.driver->disable_loop();
    } else if (aht && aht_ != nullptr) {
      aht_->set_variant(aht10::AHT10Variant::AHT20);
    }
  }
  // CO2: por I2C (SCD4x 0x62, SCD30 0x61) un sondeo por dirección, como los sensores ambientales; por UART (MH-Z19, S8)
  // uno para toda la línea. Lo que no contesta se repite antes de deshabilitar su driver.
  co2::Family co2_found[128]{};
  co2::Family uart_found = co2::Family::NONE;
  const bool has_uart = uart_ != nullptr && !uart_candidates_.empty();
  co2::probe_until_settled(*this, []() { return millis(); }, [&]() {
    bool complete = true;
    bool co2_probed[128]{};
    for (const auto &candidate : co2_candidates_) {
      const uint8_t address = candidate.address;
      if (co2_probed[address]) continue;
      co2_probed[address] = true;
      if (co2_found[address] == co2::Family::NONE) co2_found[address] = co2::detect_i2c(*this, address);
      if (co2_found[address] == co2::Family::NONE) complete = false;
    }
    if (has_uart && uart_found == co2::Family::NONE) {
      UartPort port{uart_};
      uart_found = co2::detect_uart(port);
      if (uart_found == co2::Family::NONE) complete = false;
    }
    return complete;
  });
  for (uint8_t address = 0; address < 128; ++address) {
    if (co2_found[address] == co2::Family::NONE) continue;
    ++detected_;
    co2_present_ = true;
    ESP_LOGI(TAG,"I2C 0x%02X: CO2 %s",address,co2::name(co2_found[address]));
  }
  for (const auto &candidate : co2_candidates_) {
    if (co2_found[candidate.address] != candidate.family) candidate.driver->disable_loop();
    else mark_calib_detected_(candidate.driver);
  }
  // Por UART sólo lectura; la ABC del S8 se apaga acá, como el viejo.
  if (has_uart) {
    if (uart_found != co2::Family::NONE) {
      co2_present_ = true;
      ESP_LOGI(TAG,"UART: CO2 %s",co2::name(uart_found));
    }
    for (const auto &candidate : uart_candidates_) {
      if (uart_found != candidate.family) candidate.driver->disable_loop();
      else mark_calib_detected_(candidate.driver);
    }
    if (uart_found == co2::Family::S8 && s8_ != nullptr) s8_->abc_disable();
  }
  // Calibración por slot: la NVS sólo se lee; el estado guardado vale si la familia sigue siendo la detectada.
  for (auto &slot : calib_slots_) {
    if (!slot.detected) continue;
    const std::string key = std::string("cp_co2_calib_") + slot.name;
    slot.pref = global_preferences->make_preference<uint32_t>(fnv1_hash(key.c_str()));
    uint32_t stored = 0;
    slot.pref.load(&stored);
    slot.state = co2::calib_restore(stored, slot.family);
  }
  publish_calibration_();
  set_interval("expiry",1000,[this]() {
    const uint32_t now = millis();
    for (auto *filter : filters_) filter->expire(now);
    for (auto &slot : calib_slots_) {
      if (slot.detected && slot.sensor != nullptr) slot.gate.feed(slot.sensor->get_state(), now);
    }
    evaluate_co2_alarm_();
  });
  if (co2_present_ && co2_alarm_ != nullptr) App.register_binary_sensor(co2_alarm_);
  if (co2_present_ && calib_button_ != nullptr) App.register_button(calib_button_);
  if (co2_present_ && calib_text_ != nullptr) App.register_text_sensor(calib_text_);
}
// Histéresis sobre la última lectura de cada CO2 (NaN = sin lectura). publish_state ya descarta los cambios nulos.
void Clima::evaluate_co2_alarm_() {
  if (!co2_present_) return;
  std::vector<float> ppm;
  ppm.reserve(co2_sensors_.size());
  for (auto *co2_sensor : co2_sensors_) ppm.push_back(co2_sensor->get_state());
  co2_alarm_state_ = co2::alarm(co2_alarm_state_, ppm.data(), ppm.size());
  if (co2_alarm_ != nullptr) co2_alarm_->publish_state(co2_alarm_state_);
  if (buzzer_ != nullptr) {
    if (co2_alarm_state_) buzzer_->turn_on();
    else buzzer_->turn_off();
  }
}
void Clima::mark_calib_detected_(Component *driver) {
  for (auto &slot : calib_slots_) {
    if (slot.driver == driver) slot.detected = true;
  }
}
// Calibra cada slot con la racha lista. Rechaza todo si la alarma de CO2 está prendida (sala enriquecida).
void Clima::calibrate_co2() {
  if (co2_alarm_state_) {
    ESP_LOGW(TAG, "Calibracion rechazada: alarma de CO2 activa");
    return;
  }
  const uint32_t now = millis();
  bool any = false;
  for (size_t i = 0; i < calib_slots_.size(); ++i) {
    auto &slot = calib_slots_[i];
    if (!slot.detected) continue;
    any = true;
    const uint32_t needed = slot.family == co2::Family::MHZ19 ? co2::kCalibStableMhz19Ms : co2::kCalibStableMs;
    if (const char *why = slot.gate.refuse(now, needed)) {
      ESP_LOGW(TAG, "Calibracion %s rechazada: %s (ultima lectura %.0f ppm, estable %u s de %u s)", slot.name, why,
               slot.gate.last(), static_cast<unsigned>(slot.gate.stable_ms(now) / 1000), static_cast<unsigned>(needed / 1000));
      continue;
    }
    ESP_LOGI(TAG, "Calibrando %s a 400 ppm (lectura %.0f ppm, estable %u s)", slot.name, slot.gate.last(),
             static_cast<unsigned>(slot.gate.stable_ms(now) / 1000));
    switch (slot.family) {
      case co2::Family::SCD4X: if (scd4x_ != nullptr) scd4x_->perform_forced_calibration(400); break;
      case co2::Family::SCD30: if (scd30_ != nullptr) scd30_->force_recalibration_with_reference(400); break;
      case co2::Family::MHZ19: if (mhz19_ != nullptr) mhz19_->calibrate_zero(); break;
      case co2::Family::S8: if (s8_ != nullptr) s8_->background_calibration(); break;
      default: break;
    }
    slot.gate = co2::CalibGate{};  // la lectura salta al calibrar: otra calibración espera una racha nueva
    // Un timer por slot (id numérico): otra calibración aceptada del mismo slot reemplaza el suyo.
    set_timeout(kCalibCheckTimerBase + static_cast<uint32_t>(i), co2::kCalibCheckMs, [this, i]() { finish_calibration_check_(i); });
  }
  if (!any) ESP_LOGW(TAG, "Calibracion rechazada: no hay sensor de CO2");
}
void Clima::finish_calibration_check_(size_t index) {
  auto &slot = calib_slots_[index];
  const float ppm = slot.sensor != nullptr ? slot.sensor->get_state() : NAN;
  slot.state = co2::calib_verdict(ppm);
  ESP_LOGI(TAG, "Calibracion %s a 90 s: %.0f ppm -> %s", slot.name, ppm, co2::calib_text(slot.state));
  const uint32_t stored = co2::calib_encode(slot.family, slot.state);
  slot.pref.save(&stored);
  publish_calibration_();
}
namespace {
// Orden de peor a mejor para el text sensor: no tomo > sin calibrar > ok.
int calib_severity(co2::CalibState state) {
  switch (state) {
    case co2::CalibState::kNoTomo: return 2;
    case co2::CalibState::kSinCalibrar: return 1;
    default: return 0;
  }
}
}  // namespace
void Clima::publish_calibration_() {
  if (calib_text_ == nullptr) return;
  co2::CalibState worst = co2::CalibState::kOk;
  bool any = false;
  for (const auto &slot : calib_slots_) {
    if (!slot.detected) continue;
    if (!any || calib_severity(slot.state) > calib_severity(worst)) worst = slot.state;
    any = true;
  }
  calib_text_->publish_state(co2::calib_text(any ? worst : co2::CalibState::kSinCalibrar));
}
void CalibButton::press_action() {
  if (parent_ != nullptr) parent_->calibrate_co2();
}
void Clima::dump_config() {
  ESP_LOGCONFIG(TAG,"Clima adaptativo: %u dispositivos I2C",detected_);
}
}  // namespace esphome::cp_clima
