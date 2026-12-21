#include "pca9554.h"
#include "esphome/core/log.h"

namespace esphome::pca9554 {

// for 16 bit expanders, these addresses will be doubled.
const uint8_t INPUT_REG = 0;
const uint8_t OUTPUT_REG = 1;
const uint8_t INVERT_REG = 2;
const uint8_t CONFIG_REG = 3;

static const char *const TAG = "pca9554";
static const uint32_t ADOPT_RETRY_MS = 1000;

void PCA9554Component::setup() {
  this->reg_width_ = (this->pin_count_ + 7) / 8;
  // Read the inputs first: an error only leaves the warning, and reading them last would clear the one of a failed
  // cold preload
  this->read_inputs_();
  // Los relés pueden venir prendidos de antes de un reinicio: un tropiezo del bus acá no da el chip por fallado,
  // porque ningún OFF le llegaría hasta el próximo. Lo que no se pudo leer se reintenta en la primera escritura.
  if (!this->adopt_state_(3))
    ESP_LOGE(TAG, "PCA95xx at 0x%02X: state unknown, outputs unconfirmed until it answers", this->address_);
  ESP_LOGD(TAG, "Initialization complete. Warning: %d, Error: %d", this->status_has_warning(),
           this->status_has_error());

  if (this->interrupt_pin_ != nullptr) {
    this->interrupt_pin_->setup();
    this->interrupt_pin_->attach_interrupt(&PCA9554Component::gpio_intr, this, gpio::INTERRUPT_FALLING_EDGE);
    // Don't invalidate cache on read — only invalidate when interrupt fires
    this->set_invalidate_on_read_(false);
  }
  // Disable loop until an input pin is configured via pin_mode()
  // For interrupt-driven mode, loop is re-enabled by the ISR
  // For polling mode, loop is re-enabled when pin_mode() registers an input pin
  this->disable_loop();
}
void IRAM_ATTR PCA9554Component::gpio_intr(PCA9554Component *arg) { arg->enable_loop_soon_any_context(); }
void PCA9554Component::loop() {
  // Invalidate the cache so the next digital_read() triggers a fresh I2C read
  this->reset_pin_cache_();
  // Only disable the loop once INT has actually gone HIGH. Input transitions that straddle the
  // I2C read leave INT asserted without re-firing a falling edge, which would strand us with
  // stale state forever; keep looping until the line is released so we self-heal.
  if (this->interrupt_pin_ != nullptr && this->interrupt_pin_->digital_read()) {
    this->disable_loop();
  }
}

void PCA9554Component::dump_config() {
  ESP_LOGCONFIG(TAG,
                "PCA9554:\n"
                "  I/O Pins: %d",
                this->pin_count_);
  LOG_PIN("  Interrupt Pin: ", this->interrupt_pin_);
  LOG_I2C_DEVICE(this)
  if (!this->state_known_) {
    ESP_LOGE(TAG, ESP_LOG_MSG_COMM_FAIL);
  }
}

bool PCA9554Component::digital_read_hw(uint8_t pin) {
  // Read all pins from hardware into input_mask_
  return this->read_inputs_();  // Return true if I2C read succeeded, false on error
}

bool PCA9554Component::digital_read_cache(uint8_t pin) {
  // Return the cached pin state from input_mask_
  return this->input_mask_ & (1 << pin);
}

// La interfaz de GPIO no devuelve resultado: quien necesita confirmar la escritura (las salidas de la Potencia S3,
// cp-salida.yaml) llama a write_output_mask, que dice si salió, y reintenta.
void PCA9554Component::digital_write_hw(uint8_t pin, bool value) {
  this->write_output_mask(1u << pin, value ? 1u << pin : 0);  // un error queda en el warning de write_register_
}

bool PCA9554Component::write_output_mask(uint16_t mask, uint16_t value) {
  if (!this->adopt_state_() || !this->prepare_cold_outputs_()) return false;
  // El byte lleva lo último pedido de cada canal: con lo último confirmado, escribir uno volvería a prender otro cuyo
  // OFF quedó sin confirmar.
  this->wanted_mask_ = (this->wanted_mask_ & ~mask) | (value & mask);
  if (this->wanted_mask_ == this->output_mask_ && !this->output_dirty_) return true;
  // Con error el byte puede haber entrado igual: la próxima se escribe aunque repita lo último confirmado.
  this->output_dirty_ = !this->write_register_(OUTPUT_REG, this->wanted_mask_);
  if (this->output_dirty_) return false;
  this->output_mask_ = this->wanted_mask_;
  return true;
}

void PCA9554Component::pin_mode(uint8_t pin, gpio::Flags flags) {
  if (!this->adopt_state_() || !this->prepare_cold_outputs_()) return;
  const uint16_t previous = this->config_mask_;
  if (flags == gpio::FLAG_INPUT) {
    // Clear mode mask bit
    this->config_mask_ &= ~(1 << pin);
    // Enable polling loop for input pins (not needed for interrupt-driven mode
    // where the ISR handles re-enabling loop)
    if (this->interrupt_pin_ == nullptr) {
      this->enable_loop();
    }
  } else if (flags == gpio::FLAG_OUTPUT) {
    // Set mode mask bit
    this->config_mask_ |= 1 << pin;
  }
  if (previous != this->config_mask_ && !this->write_register_(CONFIG_REG, ~this->config_mask_)) {
    this->config_mask_ = previous;
  }
}

// Adopta CONFIG y OUTPUT una sola vez, cuando los dos se pudieron leer. Hasta entonces no se escribe nada: suponer un
// arranque en frío apagaría las demás salidas. Fuera del arranque, un intento por segundo como mucho.
bool PCA9554Component::adopt_state_(uint8_t attempts) {
  if (this->state_known_) return true;
  const uint32_t now = millis();
  if (attempts == 1 && now - this->adopt_tried_ms_ < ADOPT_RETRY_MS) return false;
  this->adopt_tried_ms_ = now;
  auto read_state = [this, attempts](uint8_t reg, uint16_t &value) {
    for (uint8_t attempt = 0; attempt < attempts; ++attempt)
      if (this->read_register_(reg, value)) return true;
    return false;
  };
  uint16_t config, output;
  if (!read_state(CONFIG_REG, config) || !read_state(OUTPUT_REG, output)) return false;
  this->state_known_ = true;
  const uint16_t valid_mask = (1u << this->pin_count_) - 1u;
  this->warm_boot_ = (config & valid_mask) != valid_mask;
  if (this->warm_boot_) {
    // Adopt actual OUTPUT/CONFIG, including mixed directions. No register writes.
    this->config_mask_ = ~config & valid_mask;
    this->output_mask_ = output;
  } else {
    // All pins are still inputs. Preload LOW before any relay becomes an output.
    this->config_mask_ = 0;
    this->output_mask_ = 0;
    this->cold_preload_pending_ = true;
    this->prepare_cold_outputs_();
  }
  this->wanted_mask_ = this->output_mask_;
  return true;
}

bool PCA9554Component::prepare_cold_outputs_() {
  if (!this->cold_preload_pending_) return true;
  // Never enable a cold output until LOW was actually preloaded. A write glitch
  // remains retryable from pin_mode()/write_output_mask(), without guessing success.
  if (!this->write_register_(INVERT_REG, 0) || !this->write_register_(OUTPUT_REG, 0)) return false;
  this->cold_preload_pending_ = false;
  return true;
}

bool PCA9554Component::read_register_(uint8_t reg, uint16_t &value) {
  uint8_t data[2] = {0, 0};
  this->last_error_ = this->read_register(reg * this->reg_width_, data, this->reg_width_);
  if (this->last_error_ != i2c::ERROR_OK) {
    this->status_set_warning();
    ESP_LOGE(TAG, "read_register_(): I2C I/O error: %d", (int) this->last_error_);
    return false;
  }
  value = data[0] | (uint16_t(data[1]) << 8);
  this->status_clear_warning();
  return true;
}

bool PCA9554Component::read_inputs_() {
  uint8_t inputs[2];

  if (this->is_failed()) {
    ESP_LOGD(TAG, "Device marked failed");
    return false;
  }

  this->last_error_ = this->read_register(INPUT_REG * this->reg_width_, inputs, this->reg_width_);
  if (this->last_error_ != i2c::ERROR_OK) {
    this->status_set_warning();
    ESP_LOGE(TAG, "read_register_(): I2C I/O error: %d", (int) this->last_error_);
    return false;
  }
  this->status_clear_warning();
  this->input_mask_ = inputs[0];
  if (this->reg_width_ == 2) {
    this->input_mask_ |= inputs[1] << 8;
  }
  return true;
}

bool PCA9554Component::write_register_(uint8_t reg, uint16_t value) {
  uint8_t outputs[2];
  outputs[0] = (uint8_t) value;
  outputs[1] = (uint8_t) (value >> 8);
  this->last_error_ = this->write_register(reg * this->reg_width_, outputs, this->reg_width_);
  if (this->last_error_ != i2c::ERROR_OK) {
    this->status_set_warning();
    ESP_LOGE(TAG, "write_register_(): I2C I/O error: %d", (int) this->last_error_);
    return false;
  }

  this->status_clear_warning();
  return true;
}

float PCA9554Component::get_setup_priority() const { return setup_priority::IO; }

void PCA9554GPIOPin::setup() { pin_mode(flags_); }
void PCA9554GPIOPin::pin_mode(gpio::Flags flags) { this->parent_->pin_mode(this->pin_, flags); }
bool PCA9554GPIOPin::digital_read() { return this->parent_->digital_read(this->pin_) != this->inverted_; }
void PCA9554GPIOPin::digital_write(bool value) { this->parent_->digital_write(this->pin_, value != this->inverted_); }
size_t PCA9554GPIOPin::dump_summary(char *buffer, size_t len) const {
  return buf_append_printf(buffer, len, 0, "%u via PCA9554", this->pin_);
}

}  // namespace esphome::pca9554
