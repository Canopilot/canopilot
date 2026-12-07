#include "zigbee2mqtt.h"

#include <utility>

#include "config_json.h"
#include "gateway.h"
#include "proto_zigbee2mqtt.h"
#include "room.h"

namespace cp {

bool Zigbee2Mqtt::enqueue(const Device &device, const EntityLink &link, const Command &command, std::string &reason) {
  if (!supported_ || !connected_ || (command.on && device.zigbee_offline)) {
    reason = "(Zigbee sin conexión)";
    return false;
  }
  for (const auto &entity : device.zigbee_entities) {
    if (entity.property != link.entity || !entity.output || command.kind != CommandKind::SWITCH) continue;
    auto payload = zigbee_command(entity, command.on);
    if (payload.empty()) break;
    discard_if([&](const Command &pending) { return pending.output == command.output; });
    outbox_.push_back({settings_.mqtt_base_topic + "/" + device.name + "/set", std::move(payload), command});
    return true;
  }
  reason = "(la entidad Zigbee no acepta esa orden)";
  return false;
}

void Zigbee2Mqtt::mark_unknown_(Device &device, uint32_t now_ms) {
  device.zigbee_offline = true;
  if (device.status != DeviceStatus::CONFIRMED) return;
  discard_if([&](const Command &pending) {
    return pending.on && std::any_of(device.links.begin(), device.links.end(),
        [&](const EntityLink &link) { return link.key == pending.output; });
  });
  for (const auto &link : device.links) {
    bool climate = false;
    if (gateway_.output_link(device, link, climate)) {
      room_.on_device_unknown(link.key, now_ms, "mqtt: sin conexión");
      room_.forget_sent(link.key);
    } else room_.on_sensor_unknown(link.key, now_ms);
  }
  room_.alerts().device_offline(device.id, now_ms);
}

void Zigbee2Mqtt::on_status(bool connected, const std::string &error, uint32_t now_ms) {
  connected_ = supported_ && connected;
  error_ = error;
  // Los errores del transporte se publican en la API sin las credenciales del broker.
  for (const auto *secret : {&settings_.mqtt_password, &settings_.mqtt_user}) {
    if (secret->empty()) continue;
    size_t pos = 0;
    while ((pos = error_.find(*secret, pos)) != std::string::npos) {
      error_.replace(pos, secret->size(), "***");
      pos += 3;
    }
  }
  if (connected_) return;
  clear_outbox();
  for (auto &device : registry_.devices_mut())
    if (device.driver == DriverKind::ZIGBEE2MQTT) mark_unknown_(device, now_ms);
}

void Zigbee2Mqtt::write_status(JsonObject root) const {
  root["supported"] = supported_;
  root["connected"] = connected_;
  root["last_error"] = supported_ ? error_ : "Zigbee2MQTT no disponible en este master";
  root["devices_seen"] = devices_seen_;
}

bool Zigbee2Mqtt::alive(const Device &device, uint32_t now_ms) const {
  return connected_ && !device.zigbee_offline && device.seen_once &&
      (device.zigbee_availability_known || ms_since(device.last_seen_ms, now_ms) <= settings_.signal_max_age_s * 1000U);
}

void Zigbee2Mqtt::refresh_presence(uint32_t now_ms) {
  // Availability conserva presencia, sin renovar las lecturas.
  if (!connected_) return;
  for (const auto &device : registry_.devices()) {
    if (device.driver == DriverKind::ZIGBEE2MQTT && device.status == DeviceStatus::CONFIRMED &&
        device.zigbee_availability_known && !device.zigbee_offline && !device.zigbee_availability_offline)
      room_.on_device_seen(device.id, now_ms);
  }
}

std::vector<MqttPublish> Zigbee2Mqtt::take_outbox() {
  discard_if([&](const Command &command) { return !connected_ || !room_.command_allowed(command); });
  return std::exchange(outbox_, {});
}

std::vector<MqttPublish> Zigbee2Mqtt::take_outbox(uint32_t now_ms) {
  discard_if([&](const Command &command) { return !command.current(now_ms); });
  return take_outbox();
}

void Zigbee2Mqtt::update_catalog_(JsonArrayConst catalog, uint32_t now_ms) {
  // Un cambio de nombre/exposes no puede dejar órdenes dirigidas al topic anterior.
  for (const auto &pending : outbox_) room_.forget_sent(pending.command.output);
  clear_outbox();
  devices_seen_ = 0;
  for (JsonObjectConst item : catalog) {
    if (item["type"] == "Coordinator") continue;
    const std::string ieee = item["ieee_address"] | "";
    const std::string name = item["friendly_name"] | "";
    if (ieee.empty() || ieee.size() > 64 || !zigbee_topic_name(name)) continue;
    ++devices_seen_;
    registry_.discovered(DriverKind::ZIGBEE2MQTT, ieee, name, false, now_ms, 1883);
    const auto *found = registry_.by_host(DriverKind::ZIGBEE2MQTT, ieee, 1883);
    if (!found) continue;
    auto *device = registry_.find(found->id);
    device->zigbee_entities = zigbee_exposes(item["definition"]["exposes"]);
    device->seen_entities.clear();
    for (const auto &entity : device->zigbee_entities) device->seen_entities.push_back(entity.property);
  }
}

Zigbee2Mqtt::Applied Zigbee2Mqtt::on_message(const std::string &topic, const std::string &payload, const WallTime &wall, uint32_t now_ms) {
  if (!supported_ || settings_.mqtt_host.empty() || payload.size() > 1024U * 1024U) return Applied::NONE;
  const std::string prefix = settings_.mqtt_base_topic + "/";
  if (topic.compare(0, prefix.size(), prefix) != 0) return Applied::NONE;
  const std::string relative = topic.substr(prefix.size());
  JsonDocument doc;
  if (relative == "bridge/devices") {
    if (deserializeJson(doc, payload) || !doc.is<JsonArray>()) return Applied::NONE;
    update_catalog_(doc.as<JsonArrayConst>(), now_ms);
    return Applied::CATALOG;
  }
  for (auto &device : registry_.devices_mut()) {
    if (device.driver != DriverKind::ZIGBEE2MQTT) continue;
    if (relative == device.name + "/availability") {
      const std::string state = deserializeJson(doc, payload) ? payload : std::string(doc["state"] | "");
      if (state == "offline" || state == "online") device.zigbee_availability_known = true;
      if (state == "offline") { device.zigbee_availability_offline = true; mark_unknown_(device, now_ms); }
      else if (state == "online") {
        device.zigbee_availability_offline = false;
        device.zigbee_offline = false;
        device.seen(now_ms, wall.valid ? wall.epoch_s : 0);
        if (device.status == DeviceStatus::CONFIRMED) room_.on_device_seen(device.id, now_ms);
      }
      return Applied::NONE;
    }
    if (relative != device.name || deserializeJson(doc, payload) || !doc.is<JsonObject>()) continue;
    if (device.zigbee_availability_offline) return Applied::NONE;
    device.zigbee_offline = false;
    device.seen(now_ms, wall.valid ? wall.epoch_s : 0);
    if (device.status == DeviceStatus::CONFIRMED) room_.on_device_seen(device.id, now_ms);
    for (const auto &entity : device.zigbee_entities) {
      const auto value = zigbee_value(doc.as<JsonVariantConst>(), entity.property);
      if (value.isUnbound()) continue;  // Un mensaje parcial preserva las otras propiedades. Null invalida.
      const auto *link = registry_.link_for_entity(device, entity.property);
      if (!link) continue;
      if (!entity.output && entity.value_on.empty()) {
        room_.on_sensor(link->key, value.is<float>() && !value.is<bool>() ? value.as<float>() : NAN, now_ms, wall);
        continue;
      }
      std::string encoded;
      serializeJson(value, encoded);
      const bool on = encoded == entity.value_on;
      const bool known = on || encoded == entity.value_off;
      if (entity.output) {
        if (known) room_.on_device_state(link->key, on, wall, now_ms);
        else room_.on_device_unknown(link->key, wall, now_ms, "mqtt: estado desconocido");
      } else if (known) room_.on_sensor(link->key, on ? 1.0f : 0.0f, now_ms, wall);
      else room_.on_sensor_unknown(link->key, now_ms);
    }
    return Applied::STATE;
  }
  return Applied::NONE;
}

}  // namespace cp
