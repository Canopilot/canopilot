#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <ArduinoJson.h>
#include "io.h"

namespace cp {

class DeviceRegistry;
class DeviceGateway;
class Room;
struct Device;
struct EntityLink;
struct MasterSettings;
struct WallTime;

struct MqttPublish {
  std::string topic;
  std::string payload;
  Command command;
};

class Zigbee2Mqtt {
 public:
  // Qué cambió en un mensaje MQTT: el llamador aplica la configuración (CATALOG) o persiste el riego (STATE).
  enum class Applied { NONE, CATALOG, STATE };

  Zigbee2Mqtt(DeviceRegistry &registry, const DeviceGateway &gateway, Room &room, const MasterSettings &settings)
      : registry_(registry), gateway_(gateway), room_(room), settings_(settings) {}

  bool enqueue(const Device &device, const EntityLink &link, const Command &command, std::string &reason);
  void set_supported(bool supported) { supported_ = supported; }
  void on_status(bool connected, const std::string &error, uint32_t now_ms);
  void write_status(JsonObject root) const;
  bool connected() const { return connected_; }
  bool alive(const Device &device, uint32_t now_ms) const;
  void refresh_presence(uint32_t now_ms);
  Applied on_message(const std::string &topic, const std::string &payload, const WallTime &wall, uint32_t now_ms);
  std::vector<MqttPublish> take_outbox();
  // Con el reloj del transporte: una orden con el plazo de su atajo vencido no sale aunque el tick no haya corrido.
  std::vector<MqttPublish> take_outbox(uint32_t now_ms);
  void clear_outbox() { outbox_.clear(); }

  template<typename Predicate> void discard_if(Predicate discard) {
    outbox_.erase(std::remove_if(outbox_.begin(), outbox_.end(),
        [&](const MqttPublish &publish) { return discard(publish.command); }), outbox_.end());
  }

 private:
  void mark_unknown_(Device &device, uint32_t now_ms);
  void update_catalog_(JsonArrayConst catalog, uint32_t now_ms);

  DeviceRegistry &registry_;
  const DeviceGateway &gateway_;
  Room &room_;
  const MasterSettings &settings_;
  std::vector<MqttPublish> outbox_;
  bool supported_{true};
  bool connected_{false};
  std::string error_;
  size_t devices_seen_{0};
};

}  // namespace cp
