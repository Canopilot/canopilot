// mDNS (RFC 6762) para el master en la PC: en el ESP32 lo hace el componente mdns de ESP-IDF.
// La pregunta sale como "legacy unicast" (RFC 6762 §6.7): desde un puerto que no es el 5353, así el que responde
// contesta por unicast a ese puerto y no hace falta escuchar el 5353, que en Windows ya está tomado.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cp {

constexpr uint16_t kMdnsPort = 5353;
constexpr const char *kMdnsGroup = "224.0.0.251";

// Pregunta PTR por un servicio, p. ej. "_esphomelib._tcp.local".
std::vector<uint8_t> mdns_build_query(const std::string &service, uint16_t id);

struct MdnsInstance {
  std::string name;  // primer label de la instancia: "cp-riego"
  std::string host;  // IPv4 si vino el registro A; si no, el target del SRV ("cp-riego.local")
  uint16_t port{0};
  std::vector<std::string> txt_keys;
};

// Junta PTR, SRV, TXT y A de una respuesta (answers y additional). Agrega a `out` las instancias del
// servicio pedido que traen SRV. false si el paquete no es una respuesta válida.
bool mdns_parse_response(const uint8_t *buf, size_t len, const std::string &service, std::vector<MdnsInstance> &out);

}  // namespace cp
