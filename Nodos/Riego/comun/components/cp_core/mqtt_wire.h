// Codec MQTT 3.1.1 puro: no sockets, tiempo ni dependencias de plataforma.
#pragma once
#include <cstdint>
#include <string>
namespace cp::mqtt {
constexpr size_t kMaxPacket = 1024U * 1024U;
struct Packet { uint8_t header{0}; std::string body; };
// 1 = paquete, 0 = incompleto, -1 = tamaño/codificación inválidos.
int extract(std::string &buffer, Packet &out);
std::string frame(uint8_t header, const std::string &body);
void string_field(std::string &body, const std::string &value);
bool read_string(const std::string &body, size_t &pos, std::string &value);
std::string connect(const std::string &id, const std::string &user, const std::string &password, uint16_t keepalive);
std::string subscribe(const std::string &topic, uint16_t id = 1);
std::string publish(const std::string &topic, const std::string &payload, bool retained = false);
bool publication(const Packet &packet, std::string &topic, std::string &payload);
}  // namespace cp::mqtt
