// MQTT 3.1.1 por TCP, sin dependencias nuevas. Se incluye después de httplib.h.
// Un solo hilo posee el socket; DNS/connect/handshake nunca corren dentro del mutex del Master.
#pragma once
#include "mqtt_wire.h"
#include "config_json.h"
#include <chrono>
#include <deque>
#include <functional>
#include <thread>
#include <utility>

namespace pc {
inline bool same_mqtt(const cp::MasterSettings &a, const cp::MasterSettings &b) {
  return a.mqtt_host == b.mqtt_host && a.mqtt_port == b.mqtt_port && a.mqtt_user == b.mqtt_user &&
         a.mqtt_password == b.mqtt_password && a.mqtt_base_topic == b.mqtt_base_topic;
}
class MqttClient {
 public:
  using Clock = std::chrono::steady_clock;
  ~MqttClient() { close(); }
  void close() {
    if (socket_ != INVALID_SOCKET) httplib::detail::close_socket(socket_);
    socket_ = INVALID_SOCKET; buffer_.clear(); pending_.clear(); ready_ = false; ping_pending_ = false;
  }
  bool open(const cp::MasterSettings &settings, const std::string &id, std::string &error) {
    close();
    httplib::Error socket_error;
    socket_ = httplib::detail::create_client_socket(settings.mqtt_host, "", settings.mqtt_port, AF_UNSPEC,
                true, false, nullptr, 2, 0, 2, 0, 2, 0, "", socket_error);
    if (socket_ == INVALID_SOCKET) { error = "MQTT TCP connection failed"; return false; }
    httplib::detail::set_nonblocking(socket_, true);
    last_tx_ = Clock::now();
    if (!send(cp::mqtt::connect(id, settings.mqtt_user, settings.mqtt_password, 30))) {
      error = "MQTT CONNECT write failed"; close(); return false;
    }
    cp::mqtt::Packet packet;
    if (!wait_packet(packet) || packet.header != 0x20 || packet.body.size() != 2 ||
        packet.body[0] != 0 || packet.body[1] != 0) {
      error = "MQTT CONNACK rejected or timed out"; close(); return false;
    }
    if (!send(cp::mqtt::subscribe(settings.mqtt_base_topic + "/#"))) {
      error = "MQTT SUBSCRIBE write failed"; close(); return false;
    }
    const auto suback_deadline = Clock::now() + std::chrono::seconds(3);
    while (Clock::now() < suback_deadline) {
      if (!wait_packet(packet, suback_deadline)) {
        error = "MQTT SUBACK rejected or timed out"; close(); return false;
      }
      if (packet.header == 0x90) {
        if (packet.body != std::string("\0\1\0", 3)) {
          error = "MQTT SUBACK rejected"; close(); return false;
        }
        ready_ = true; error.clear(); return true;
      }
      std::string topic, payload;
      if (!cp::mqtt::publication(packet, topic, payload)) {
        error = "MQTT unexpected packet before SUBACK"; close(); return false;
      }
      pending_.emplace_back(std::move(topic), std::move(payload));
    }
    error = "MQTT SUBACK rejected or timed out"; close(); return false;
  }
  // Socket no bloqueante: si no admite todo el frame se cierra; nunca queda un frame truncado en uso.
  bool send(const std::string &packet) {
    if (socket_ == INVALID_SOCKET || packet.empty()) return false;
    size_t pos = 0;
    while (pos < packet.size()) {
      if (httplib::detail::select_write(socket_, 0, 0) <= 0) { close(); return false; }
#ifdef MSG_NOSIGNAL
      const int flags = MSG_NOSIGNAL;
#else
      const int flags = 0;
#endif
      const auto count = ::send(socket_, packet.data() + pos, static_cast<int>(packet.size() - pos), flags);
      if (count <= 0) { close(); return false; }
      pos += static_cast<size_t>(count);
    }
    last_tx_ = Clock::now(); return true;
  }
  bool pump(const std::function<void(const std::string &, const std::string &)> &message, std::string &error) {
    if (!ready_) return false;
    int processed = 0;
    while (!pending_.empty() && processed < 64) {
      auto queued = std::move(pending_.front());
      pending_.pop_front();
      message(queued.first, queued.second);
      ++processed;
    }
    cp::mqtt::Packet packet;
    // Tope por vuelta: evita que un productor muy activo monopolice el hilo.
    for (; processed < 64; ++processed) {
      const int result = receive(packet);
      if (result < 0) { error = "MQTT connection closed or invalid packet"; close(); return false; }
      if (!result) break;
      if (packet.header == 0xD0 && packet.body.empty()) ping_pending_ = false;
      else {
        std::string topic, payload;
        if (!cp::mqtt::publication(packet, topic, payload)) {
          error = "MQTT unexpected packet"; close(); return false;
        }
        message(topic, payload);
      }
    }
    const auto now = Clock::now();
    if (ping_pending_ && now - ping_sent_ >= std::chrono::seconds(10)) {
      error = "MQTT PINGRESP timeout"; close(); return false;
    }
    if (!ping_pending_ && now - last_tx_ >= std::chrono::seconds(15)) {
      if (!send(cp::mqtt::frame(0xC0, ""))) { error = "MQTT PINGREQ write failed"; return false; }
      ping_sent_ = now; ping_pending_ = true;
    }
    return true;
  }
 private:
  bool wait_packet(cp::mqtt::Packet &packet) {
    return wait_packet(packet, Clock::now() + std::chrono::seconds(3));
  }
  bool wait_packet(cp::mqtt::Packet &packet, Clock::time_point end) {
    while (Clock::now() < end) {
      const int result = receive(packet);
      if (result != 0) return result > 0;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
  }
  int receive(cp::mqtt::Packet &packet) {
    const int buffered = cp::mqtt::extract(buffer_, packet);
    if (buffered != 0) return buffered;
    const auto readable = httplib::detail::select_read(socket_, 0, 0);
    if (readable < 0) return -1;
    if (!readable) return 0;
    char chunk[8192];
    const auto count = ::recv(socket_, chunk, sizeof(chunk), 0);
    if (count <= 0 || buffer_.size() + count > cp::mqtt::kMaxPacket + 5) return -1;
    buffer_.append(chunk, static_cast<size_t>(count));
    return cp::mqtt::extract(buffer_, packet);
  }
  socket_t socket_{INVALID_SOCKET};
  std::string buffer_;
  std::deque<std::pair<std::string, std::string>> pending_;
  bool ready_{false}, ping_pending_{false};
  Clock::time_point last_tx_, ping_sent_;
};
}  // namespace pc
