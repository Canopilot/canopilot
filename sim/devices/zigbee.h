// Mini broker MQTT + puente Zigbee2MQTT falso. Sólo loopback/pruebas; no sustituye Mosquitto.
#pragma once
#include "mqtt_wire.h"

class FakeZigbee {
 public:
  FakeZigbee(int port, int admin, std::string bind) : port_(port), admin_(admin), bind_(std::move(bind)) {}
  void run() {
    retained_["zigbee2mqtt/bridge/devices"] = R"([
      {"ieee_address":"0x00","friendly_name":"Coordinator","type":"Coordinator"},
      {"ieee_address":"0x01","friendly_name":"zig-plug","type":"Router","definition":{"exposes":[
        {"type":"switch","features":[{"type":"binary","property":"state","access":7,"value_on":"ON","value_off":"OFF"}]},
        {"type":"numeric","property":"power","access":1,"unit":"W"}]}},
      {"ieee_address":"0x02","friendly_name":"zig-clima","type":"EndDevice","definition":{"exposes":[
        {"type":"numeric","property":"temperature","access":1,"unit":"°C"},
        {"type":"numeric","property":"humidity","access":1,"unit":"%"}]}},
      {"ieee_address":"0x03","friendly_name":"zig-soil","type":"EndDevice","definition":{"exposes":[
        {"type":"numeric","property":"soil_moisture","access":1,"unit":"%"}]}}
    ])";
    retained_["zigbee2mqtt/zig-plug"] = R"({"state":"OFF","power":0})";
    retained_["zigbee2mqtt/zig-clima"] = R"({"temperature":24,"humidity":60})";
    retained_["zigbee2mqtt/zig-soil"] = R"({"soil_moisture":42})";
    for (const char *name : {"zig-plug", "zig-clima", "zig-soil"})
      retained_[std::string("zigbee2mqtt/") + name + "/availability"] = R"({"state":"online"})";
    std::thread([this]() {
      httplib::Server server;
      server.Get("/sim/state", [this](const auto &, auto &res) {
        std::lock_guard<std::mutex> lock(mutex_);
        res.set_content(std::string("{\"on\":") + (on_ ? "true" : "false") +
                        ",\"commands\":" + std::to_string(commands_) +
                        ",\"connects\":" + std::to_string(connects_) +
                        ",\"pings\":" + std::to_string(pings_) + "}", "application/json");
      });
      server.Post("/sim/drop", [this](const auto &, auto &res) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto &client : clients_) ::shutdown(client->socket, 2);
        res.set_content("{}", "application/json");
      });
      server.Post("/sim/offline", [this](const auto &, auto &res) {
        std::lock_guard<std::mutex> lock(mutex_);
        broadcast_("zigbee2mqtt/zig-plug/availability", R"({"state":"offline"})");
        res.set_content("{}", "application/json");
      });
      server.listen(bind_, admin_);
    }).detach();
    const socket_t listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in address{}; address.sin_family = AF_INET; address.sin_port = htons(static_cast<uint16_t>(port_));
    inet_pton(AF_INET, bind_.c_str(), &address.sin_addr);
    if (::bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 || ::listen(listener, 8) != 0) {
      std::printf("zigbee fake: no se pudo abrir el broker\n"); httplib::detail::close_socket(listener); return;
    }
    std::printf("zigbee fake en %s:%d, admin %d\n", bind_.c_str(), port_, admin_); std::fflush(stdout);
    for (;;) {
      const auto socket = ::accept(listener, nullptr, nullptr);
      if (socket == INVALID_SOCKET) break;
      auto client = std::make_shared<Client>(); client->socket = socket;
      std::thread([this, client]() { session_(client); }).detach();
    }
    httplib::detail::close_socket(listener);
  }
 private:
  struct Client { socket_t socket{INVALID_SOCKET}; bool subscribed{false}; };
  static bool send_(socket_t socket, const std::string &frame) {
    size_t pos = 0;
    while (pos < frame.size()) {
#ifdef MSG_NOSIGNAL
      const int flags = MSG_NOSIGNAL;
#else
      const int flags = 0;
#endif
      const auto count = ::send(socket, frame.data() + pos, static_cast<int>(frame.size() - pos), flags);
      if (count <= 0) return false;
      pos += static_cast<size_t>(count);
    }
    return true;
  }
  void broadcast_(const std::string &topic, const std::string &payload) {
    retained_[topic] = payload;
    for (const auto &client : clients_) if (client->subscribed)
      if (!send_(client->socket, cp::mqtt::publish(topic, payload))) ::shutdown(client->socket, 2);
  }
  void session_(const std::shared_ptr<Client> &client) {
    // Plazo real de keepalive (CONNECT anuncia 30 s); sockets de prueba con timeout.
    httplib::detail::set_socket_opt_time(client->socket, SOL_SOCKET, SO_RCVTIMEO, 45, 0);
    httplib::detail::set_socket_opt_time(client->socket, SOL_SOCKET, SO_SNDTIMEO, 2, 0);
    bool connected = false, good = true;
    std::string buffer;
    while (good) {
      cp::mqtt::Packet packet;
      int result = cp::mqtt::extract(buffer, packet);
      if (result == 0) {
        char chunk[8192]; const auto count = ::recv(client->socket, chunk, sizeof(chunk), 0);
        if (count <= 0 || buffer.size() + count > cp::mqtt::kMaxPacket + 5) break;
        buffer.append(chunk, static_cast<size_t>(count)); continue;
      }
      if (result < 0) break;
      std::lock_guard<std::mutex> lock(mutex_);
      if (!connected) {
        size_t pos = 0; std::string protocol, id, user, password;
        good = packet.header == 0x10 && cp::mqtt::read_string(packet.body, pos, protocol) && protocol == "MQTT" &&
               pos + 4 <= packet.body.size() && packet.body[pos] == 4 &&
               static_cast<uint8_t>(packet.body[pos + 1]) == 0xC2;
        if (good) {
          pos += 4;
          good = cp::mqtt::read_string(packet.body, pos, id) && !id.empty() &&
                 cp::mqtt::read_string(packet.body, pos, user) && cp::mqtt::read_string(packet.body, pos, password) &&
                 pos == packet.body.size() && user == "sim" && password == "fixture";
        }
        send_(client->socket, cp::mqtt::frame(0x20, std::string("\0", 1) + (good ? '\0' : '\5')));
        if (good) { connected = true; ++connects_; clients_.push_back(client); }
      } else if (packet.header == 0x82) {
        size_t pos = 2; std::string topic;
        good = packet.body.size() >= 3 && cp::mqtt::read_string(packet.body, pos, topic) &&
               topic == "zigbee2mqtt/#" && pos + 1 == packet.body.size() && packet.body[pos] == 0;
        if (good) {
          good = send_(client->socket, cp::mqtt::frame(0x90, packet.body.substr(0, 2) + '\0'));
          client->subscribed = true;
          for (const auto &kv : retained_) good = good && send_(client->socket, cp::mqtt::publish(kv.first, kv.second, true));
        }
      } else if (packet.header == 0xC0 && packet.body.empty()) {
        ++pings_; good = send_(client->socket, cp::mqtt::frame(0xD0, ""));
      } else if (packet.header == 0xE0) break;
      else {
        std::string topic, payload;
        good = cp::mqtt::publication(packet, topic, payload);
        if (good && topic == "zigbee2mqtt/zig-plug/set") {
          JsonDocument doc;
          if (!deserializeJson(doc, payload) && (doc["state"] == "ON" || doc["state"] == "OFF")) {
            on_ = doc["state"] == "ON"; ++commands_;
            broadcast_("zigbee2mqtt/zig-plug", on_ ? R"({"state":"ON","power":80})" : R"({"state":"OFF","power":0})");
          }
        }
      }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    clients_.erase(std::remove(clients_.begin(), clients_.end(), client), clients_.end());
    httplib::detail::close_socket(client->socket);
  }
  int port_, admin_;
  std::string bind_;
  std::mutex mutex_;
  std::map<std::string, std::string> retained_;
  std::vector<std::shared_ptr<Client>> clients_;
  bool on_{false};
  int commands_{0}, connects_{0}, pings_{0};
};
