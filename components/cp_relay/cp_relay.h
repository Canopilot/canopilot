#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/core/hal.h"
#include "esphome/core/preferences.h"

namespace esphome::cp_relay {
class Relay;
inline std::array<Relay *, 12> relays{};
inline uint8_t selected_port = 7;
inline bool port_loaded = false;
inline ESPPreferenceObject port_preference;

inline uint8_t valve_port() {
  if (!port_loaded) {
    port_preference = global_preferences->make_preference<uint8_t>(0x43505200u);
    uint8_t saved;
    if (port_preference.load(&saved) && saved >= 1 && saved <= relays.size() && relays[saved - 1])
      selected_port = saved;
    port_loaded = true;
  }
  return selected_port;
}

class Relay : public Component {
 public:
  void set_channel(uint8_t channel) { channel_ = channel; relays[channel - 1] = this; }
  void set_pin(GPIOPin *pin) { pin_ = pin; }
  void set_default_nc(bool nc) { nc_ = nc; }
  // Puerto de fábrica de la válvula (CH7 si ninguna salida lo pide): una placa con menos canales elige uno propio.
  void set_valve_default() { selected_port = channel_; }
  void set_lamp_capable(bool capable) { lamp_capable_ = lamp_member_ = capable; }
  // Fuera del grupo de fábrica aunque pueda entrar: el usuario lo suma desde el master (queda en flash).
  void set_lamp_default(bool member) { lamp_member_ = lamp_capable_ && member; }
  void set_writer(std::function<bool(bool)> writer) { writer_ = std::move(writer); }
  void set_lamp_permission(std::function<bool(bool)> permission) { lamp_permission_ = std::move(permission); }
  bool write_gpio(bool energized) { pin_->digital_write(energized); return true; }
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  void setup() override {
    valve_port();
    preference_ = global_preferences->make_preference<bool>(0x43505210u + channel_);
    preference_.load(&nc_);
    lamp_preference_ = global_preferences->make_preference<bool>(0x43505220u + channel_);
    if (lamp_capable_) lamp_preference_.load(&lamp_member_);
    if (is_valve() && lamp_member_) {
      lamp_member_ = false;
      lamp_preference_.save(&lamp_member_);
      global_preferences->sync();
    }
    // Precarga OFF con la polaridad restaurada ANTES de habilitar el pin.
    const bool preloaded = write_coil_(nc_);
    if (preloaded) pin_->setup();
    ready_ = confirmed_ = preloaded && write_coil_(nc_);
    if (!ready_) failed_ms_ = millis() - RETRY_MS;  // Ese OFF se repite ya en la primera vuelta del loop.
  }
  void loop() override {
    // Un fallo al arrancar mantiene bloqueado ON y reintenta OFF.
    if (!ready_) {
      if (!retry_due_()) return;
      failed_ms_ = millis();
      if (!write_coil_(nc_)) return;
      pin_->setup();
      ready_ = confirmed_ = write_coil_(nc_);
    }
    if (is_lamp()) {
      lamp_write(lamp_requested_);  // Revalida el plazo también al reintentar I2C.
    } else if (!confirmed_ && retry_due_()) {
      // Una escritura con error puede haber entrado igual: se repite hasta confirmarla. Un ON, sólo si lo siguen
      // pidiendo; el de la válvula es un pulso, así que se cierra.
      drive(target_ && requested());
    }
  }
  bool is_nc() const { return nc_; }
  bool is_on() const { return on_; }
  // Falso si la última escritura no se confirmó, desde el OFF del arranque: el relé puede no estar como dice is_on().
  bool confirmed() const { return confirmed_; }
  // Prendido, o en duda: para lo que cuenta marcha y descanso.
  bool may_be_on() const { return on_ || !confirmed_; }
  // Un apagado que no se pudo confirmar figura prendido. Con un ON pedido no: ahí lo que falta es el ON, y tiene
  // que figurar apagado para que el master avise que no obedece.
  bool off_pending() const { return !confirmed() && !lamp_requested_ && !requested(); }
  uint32_t revision() const { return revision_; }
  bool is_valve() const { return channel_ == selected_port; }
  bool is_lamp_member() const { return lamp_capable_ && lamp_member_; }
  bool is_lamp() const { return is_lamp_member() && !is_valve(); }
  bool is_reserved() const { return is_valve() || is_lamp(); }
  bool requested() const { return requested_ && !is_reserved(); }
  void request(bool on) { requested_ = on && !is_reserved(); }
  bool common_write(bool on) {
    if (is_reserved()) { requested_ = false; return !on; }
    return drive(on);
  }
  bool lamp_write(bool on) {
    // Un output del grupo nunca toca un canal cedido a Salida N o CO2.
    if (!is_lamp()) return true;
    // Sin master el permiso conserva lo prendido. Con el OFF sin confirmar on_ sigue en true, y eso no se conserva.
    if (on && lamp_permission_ && !lamp_permission_(on_ && lamp_requested_)) on = false;
    lamp_requested_ = on;
    if (confirmed_ && on_ == on) return true;
    // El loop repite lo que I2C no confirmó, incluso el OFF. Un cambio de orden no espera ese segundo.
    if (!confirmed_ && target_ == on && !retry_due_()) return false;
    return drive(on);
  }
  bool lamp_ready() const { return !is_lamp() || (on_ && confirmed_); }
  bool set_lamp_member(bool member) {
    if (!lamp_capable_ || (member && is_valve())) return false;
    if (member == lamp_member_) return true;
    if (!is_valve() && !drive(false)) return false;
    clear_request();
    lamp_member_ = member;
    lamp_preference_.save(&lamp_member_);
    global_preferences->sync();
    return true;
  }
  bool drive(bool on) {
    if (on && !ready_) return false;
    target_ = on;
    confirmed_ = write_coil_(on != nc_);
    if (!confirmed_) {
      failed_ms_ = millis();
      return false;
    }
    on_ = on;
    return true;
  }
  bool set_nc(bool nc) {
    requested_ = false;
    lamp_requested_ = false;
    if (nc == nc_) return true;
    // La válvula de CO2 va en NA: en NC, sin corriente en el relé queda abierta. De NC a NA sí pasa.
    if (nc && is_valve()) return false;
    // Primero OFF con el contacto anterior; recién después cambia la polaridad.
    if (!drive(false)) return false;
    if (!write_coil_(nc)) {
      confirmed_ = false;  // Pudo entrar: con el contacto de antes eso es ON. El loop reescribe el OFF.
      failed_ms_ = millis();
      return false;
    }
    nc_ = nc;
    ++revision_;
    preference_.save(&nc_);
    global_preferences->sync();
    return true;
  }
  void clear_request() { requested_ = lamp_requested_ = false; ++revision_; }

 protected:
  static constexpr uint32_t RETRY_MS = 1000;  // Con el bus caído, un intento por segundo y no uno por vuelta.
  bool retry_due_() const { return millis() - failed_ms_ >= RETRY_MS; }
  bool write_coil_(bool energized) {
    if (writer_) return writer_(energized);
    pin_->digital_write(energized);
    return true;  // GPIO no tiene confirmación de escritura.
  }
  GPIOPin *pin_{nullptr};
  std::function<bool(bool)> writer_;
  std::function<bool(bool)> lamp_permission_;
  ESPPreferenceObject preference_;
  ESPPreferenceObject lamp_preference_;
  uint8_t channel_{0};
  bool nc_{false};
  bool on_{false};
  bool requested_{false};
  bool ready_{false};
  bool confirmed_{false};
  bool target_{false};  // Lo último que se intentó escribir.
  uint32_t failed_ms_{0};
  bool lamp_capable_{false};
  bool lamp_member_{false};
  bool lamp_requested_{false};
  uint32_t revision_{0};
};

inline bool valve_write(bool on) {
  auto *relay = relays[valve_port() - 1];
  return relay && relay->drive(on);
}

// La válvula quedó guardada en NC (un firmware anterior lo dejaba): se avisa, no se le cambia el contacto sola.
inline bool valve_nc() {
  auto *relay = relays[valve_port() - 1];
  return relay && relay->is_nc();
}

inline bool valve_off_pending() {
  auto *relay = relays[valve_port() - 1];
  return relay && relay->off_pending();
}
inline bool lamps_off_pending() {
  for (auto *relay : relays)
    if (relay && relay->is_lamp() && relay->off_pending()) return true;
  return false;
}
inline bool all_confirmed() {
  for (auto *relay : relays)
    if (relay && !relay->confirmed()) return false;
  return true;
}

inline bool select_valve(uint8_t port) {
  if (port < 1 || port > relays.size() || !relays[port - 1]) return false;
  auto *old = relays[valve_port() - 1];
  auto *next = relays[port - 1];
  if (next != old && next->is_nc()) return false;  // La válvula va en NA.
  // No se libera el puerto anterior ni se toma el nuevo hasta confirmar ambos OFF.
  if (!old || !old->drive(false) || !next->drive(false)) return false;
  old->clear_request();
  next->clear_request();
  // CO2 queda fuera del grupo aun después de cambiarlo a otro puerto.
  if (next->is_lamp_member() && !next->set_lamp_member(false)) return false;
  selected_port = port;
  port_preference.save(&selected_port);
  global_preferences->sync();
  return true;
}
}  // namespace esphome::cp_relay
