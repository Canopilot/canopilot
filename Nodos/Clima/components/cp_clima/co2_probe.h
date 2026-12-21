#pragma once
#include "probe.h"
#include <cstddef>
#include <cstdint>

// Sonda de CO2 por protocolo, sin dependencia de ESPHome. Reusa el bus, exchange y los CRC de probe.h (clima).
// Decide sólo la familia de CO2: SCD4x 0x62, SCD30 0x61 por I2C; MH-Z19 y S8 por UART. BMP/BME no pasa por acá.
//
// Reglas de gas en este archivo:
//  - UART: sólo comandos de lectura (MH-Z19 0x86, S8 Modbus 0x04). Nunca zero, span, ABC ni rango.
//  - I2C: sólo lecturas, más el stop de medición del SCD4x (0x3F86, scd4x.cpp:23) que el driver manda en su setup.
//    Nunca calibración ni autocalibración (ASC): eso lo hace el driver, no la sonda.
namespace co2 {
enum class Family : uint8_t { NONE, SCD4X, SCD30, MHZ19, S8 };

inline const char *name(Family family) {
  switch (family) {
    case Family::SCD4X: return "SCD4x";
    case Family::SCD30: return "SCD30";
    case Family::MHZ19: return "MH-Z19";
    case Family::S8: return "SenseAir S8";
    default: return "ninguno";
  }
}

inline bool is_uart(Family family) { return family == Family::MHZ19 || family == Family::S8; }

// Puerto UART. read devuelve cuántos bytes llegaron antes de timeout_ms; menos de size = trama incompleta.
struct Serial {
  virtual ~Serial() = default;
  virtual void write(const uint8_t *data, size_t size) = 0;
  virtual size_t read(uint8_t *data, size_t size, uint32_t timeout_ms) = 0;
  virtual void flush() = 0;
  virtual void wait(uint32_t ms) = 0;
};

// CRC-16 de Modbus RTU (polinomio 0xA001, inicio 0xFFFF). En la trama va el byte bajo primero.
inline uint16_t crc16(const uint8_t *data, size_t size) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit)
      crc = (crc & 0x0001) ? static_cast<uint16_t>((crc >> 1) ^ 0xA001) : static_cast<uint16_t>(crc >> 1);
  }
  return crc;
}

// MH-Z19: byte 8 = 0xFF - suma(bytes 1..7) + 1, igual que mhz19_checksum() del driver ESPHome.
inline uint8_t mhz19_checksum(const uint8_t *frame) {
  uint8_t sum = 0;
  for (uint8_t i = 1; i < 8; ++i) sum = static_cast<uint8_t>(sum + frame[i]);
  return static_cast<uint8_t>(0xFF - sum + 0x01);
}

// SCD4x (0x62): stop de medición 0x3F86 (scd4x.cpp:23), 500 ms de espera como el setup del driver (scd4x.cpp:39),
// y serial 0x3682 de 3 palabras. Sin ACK en el stop, no hay sensor.
// SCD30 (0x61): firmware 0xD100 de 3 palabras (scd30.cpp:34). Si no se lee, el driver también falla: la sonda y
// el driver tienen que coincidir.
inline Family detect_i2c(clima::Bus &bus, uint8_t address) {
  uint8_t data[9]{};
  if (address == 0x62) {
    const uint8_t stop[]{0x3F, 0x86}, serial[]{0x36, 0x82};
    if (!bus.write(address, stop, sizeof stop)) return Family::NONE;
    bus.wait(500);
    if (clima::exchange(bus, address, serial, sizeof serial, 1, data, 9) && clima::words_ok(data, 9))
      return Family::SCD4X;
  } else if (address == 0x61) {
    const uint8_t firmware[]{0xD1, 0x00};
    if (clima::exchange(bus, address, firmware, sizeof firmware, 0, data, 9) && clima::words_ok(data, 9))
      return Family::SCD30;
  }
  return Family::NONE;
}

// Tras un corte de luz el sensor arranca junto con la placa y puede tardar más que ella en contestar. Lo que no
// contesta se vuelve a sondear hasta kSettleMs desde el arranque; recién ahí se da por ausente.
constexpr uint32_t kSettleMs = 3000;
constexpr uint32_t kRetryMs = 250;
// round sondea lo que falta y devuelve true si ya no falta nada; uptime da los milisegundos desde el arranque.
template<typename Uptime, typename Round> void probe_until_settled(clima::Bus &bus, Uptime uptime, Round round) {
  while (true) {
    const bool last = uptime() >= kSettleMs;
    if (round() || last) return;
    bus.wait(kRetryMs);
  }
}

// MH-Z19 y S8 comparten la línea UART a 9600. Primero el MH-Z19 (trama de 9 bytes, checksum); si no, el S8
// (Modbus, 13 bytes, CRC-16). Los dos son lecturas. El 0x00 de despertar antes del S8 no es un comando: sólo lo
// despierta (así lo hace la sonda vieja).
inline Family detect_uart(Serial &port) {
  const uint8_t mhz19_read[]{0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
  uint8_t mhz[9]{};
  port.flush();
  port.write(mhz19_read, sizeof mhz19_read);
  port.wait(50);
  if (port.read(mhz, sizeof mhz, 200) == sizeof mhz && mhz[0] == 0xFF && mhz[1] == 0x86 &&
      mhz19_checksum(mhz) == mhz[8])
    return Family::MHZ19;

  const uint8_t wake = 0x00;
  const uint8_t s8_read[]{0xFE, 0x04, 0x00, 0x00, 0x00, 0x04, 0xE5, 0xC6};
  uint8_t s8[13]{};
  port.flush();
  port.write(&wake, 1);
  port.wait(5);
  port.write(s8_read, sizeof s8_read);
  if (port.read(s8, sizeof s8, 200) == sizeof s8 && s8[0] == 0xFE && s8[1] == 0x04 &&
      crc16(s8, 11) == static_cast<uint16_t>(s8[11] | (s8[12] << 8)))
    return Family::S8;
  return Family::NONE;
}
}  // namespace co2
