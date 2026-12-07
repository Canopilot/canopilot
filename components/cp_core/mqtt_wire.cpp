#include "mqtt_wire.h"
namespace cp::mqtt {
int extract(std::string &buffer, Packet &out) {
  if (buffer.size() < 2) return 0;
  size_t length = 0, multiplier = 1, pos = 1;
  for (unsigned count = 0; count < 4; ++count) {
    if (pos >= buffer.size()) return 0;
    const auto byte = static_cast<uint8_t>(buffer[pos++]);
    length += (byte & 127U) * multiplier;
    if (length > kMaxPacket) return -1;
    if (!(byte & 128U)) {
      if (pos + length > buffer.size()) return 0;
      out.header = static_cast<uint8_t>(buffer[0]); out.body = buffer.substr(pos, length);
      buffer.erase(0, pos + length); return 1;
    }
    multiplier *= 128U;
  }
  return -1;
}
std::string frame(uint8_t header, const std::string &body) {
  if (body.size() > kMaxPacket) return "";
  std::string result(1, static_cast<char>(header));
  size_t length = body.size();
  do {
    uint8_t byte = length % 128U; length /= 128U;
    if (length) byte |= 128U;
    result.push_back(static_cast<char>(byte));
  } while (length);
  return result + body;
}
void string_field(std::string &body, const std::string &value) {
  body.push_back(static_cast<char>(value.size() >> 8)); body.push_back(static_cast<char>(value.size() & 255)); body += value;
}
bool read_string(const std::string &body, size_t &pos, std::string &value) {
  if (pos + 2 > body.size()) return false;
  const size_t len = static_cast<uint8_t>(body[pos]) * 256U + static_cast<uint8_t>(body[pos + 1]); pos += 2;
  if (pos + len > body.size()) return false;
  value = body.substr(pos, len); pos += len; return true;
}
std::string connect(const std::string &id, const std::string &user, const std::string &password, uint16_t keepalive) {
  if (id.empty() || id.size() > 65535 || user.size() > 65535 || password.size() > 65535 ||
      (!password.empty() && user.empty())) return "";
  std::string body; string_field(body, "MQTT"); body.push_back(4);
  body.push_back(static_cast<char>(2U | (!user.empty() ? 128U : 0U) | (!password.empty() ? 64U : 0U)));
  body.push_back(static_cast<char>(keepalive >> 8)); body.push_back(static_cast<char>(keepalive & 255));
  string_field(body, id);
  if (!user.empty()) string_field(body, user);
  if (!password.empty()) string_field(body, password);
  return frame(0x10, body);
}
std::string subscribe(const std::string &topic, uint16_t id) {
  if (topic.empty() || topic.size() > 65535 || id == 0) return "";
  std::string body; body.push_back(static_cast<char>(id >> 8)); body.push_back(static_cast<char>(id & 255));
  string_field(body, topic); body.push_back(0); return frame(0x82, body);
}
std::string publish(const std::string &topic, const std::string &payload, bool retained) {
  if (topic.empty() || topic.size() > 65535 || topic.find_first_of("+#") != std::string::npos) return "";
  std::string body; string_field(body, topic); body += payload; return frame(retained ? 0x31 : 0x30, body);
}
bool publication(const Packet &packet, std::string &topic, std::string &payload) {
  // Se pidió QoS0: no se implementan intercambios de ACK para QoS1/2.
  if ((packet.header & 0xFE) != 0x30) return false;
  size_t pos = 0;
  if (!read_string(packet.body, pos, topic) || topic.empty() || topic.find_first_of("+#") != std::string::npos) return false;
  payload = packet.body.substr(pos); return true;
}
}  // namespace cp::mqtt
