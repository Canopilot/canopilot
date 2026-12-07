// SNTP (RFC 4330): el master responde la hora a los nodos por UDP/123.
// Paquete de 48 bytes, modo 4, stratum != 0, transmit timestamp en el offset 40 con época 1900.
#pragma once
#include <cstddef>
#include <cstdint>

namespace cp {

constexpr size_t kSntpPacketSize = 48;
// Segundos entre 1900-01-01 (época NTP) y 1970-01-01 (época Unix). RFC 868 / RFC 5905.
constexpr uint32_t kNtpUnixOffset = 2208988800UL;

struct SntpRequest {
  uint8_t version{4};
  uint8_t poll{0};
  uint8_t transmit[8]{};  // se copia al originate de la respuesta
};

// Acepta un pedido de cliente (modo 3). false si es corto o no es de cliente.
bool sntp_parse_request(const uint8_t *buf, size_t len, SntpRequest &out);

// Arma la respuesta de 48 bytes a partir de la hora Unix (segundos y milisegundos).
// El que llama decide no responder sin hora válida.
void sntp_build_response(const SntpRequest &request, int64_t unix_s, uint32_t millis_part, uint8_t stratum,
                         uint8_t out[kSntpPacketSize]);

// Lee una respuesta de servidor (modo 4, stratum != 0). Lo usa el simulador y los tests.
bool sntp_parse_response(const uint8_t *buf, size_t len, int64_t &unix_s, uint8_t &stratum);

// Pedido de cliente como el que manda lwIP (LI 0, VN 4, modo 3) con un transmit timestamp.
void sntp_build_request(int64_t unix_s, uint8_t out[kSntpPacketSize]);

}  // namespace cp
