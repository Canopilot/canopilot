#pragma once
#include <cstddef>
#include <cstdint>

// Protocol-only discovery. No ESPHome dependency: the same code runs against
// the real bus and the scripted bus in tests. ACK alone never selects an SHT.
namespace clima {
enum class Family : uint8_t { NONE, SHT3X, SHT4X, AHT10, AHT20, HT21, BME280, BH1750, BMP280 };
struct Bus {
  virtual ~Bus() = default;
  virtual bool write(uint8_t address, const uint8_t *data, size_t size) = 0;
  virtual bool read(uint8_t address, uint8_t *data, size_t size) = 0;
  virtual void wait(uint32_t ms) = 0;
};
inline uint8_t crc8(const uint8_t *data, size_t size, uint8_t seed) {
  uint8_t crc = seed;
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit)
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31) : static_cast<uint8_t>(crc << 1);
  }
  return crc;
}
inline bool words_ok(const uint8_t *data, size_t size, uint8_t seed = 0xFF) {
  if (size == 0 || size % 3) return false;
  for (size_t i = 0; i < size; i += 3)
    if (crc8(data + i, 2, seed) != data[i + 2]) return false;
  return true;
}
inline bool exchange(Bus &bus, uint8_t address, const uint8_t *cmd, size_t cmd_size,
                     uint32_t wait_ms, uint8_t *data, size_t size) {
  if (!bus.write(address, cmd, cmd_size)) return false;
  if (wait_ms) bus.wait(wait_ms);
  return bus.read(address, data, size);
}
inline Family detect(Bus &bus, uint8_t address) {
  // Only these addresses belong to the supported catalog. No general-call reset.
  if (address != 0x44 && address != 0x45 && address != 0x46 && address != 0x38 &&
      address != 0x40 && address != 0x76 && address != 0x77 && address != 0x23 && address != 0x5C)
    return Family::NONE;
  if (!bus.write(address, nullptr, 0)) return Family::NONE;
  uint8_t data[7]{};
  if (address == 0x44 || address == 0x45 || address == 0x46) {
    const uint8_t serial4[]{0x89}, serial3[]{0x36,0x82}, measure3[]{0x24,0x00};
    // Some SHT3x-compatible modules do not implement the serial-number command: the measurement covers them.
    auto sht3x = [&] {
      return address != 0x46 &&
             ((exchange(bus,address,serial3,2,2,data,6) && words_ok(data,6)) ||
              (exchange(bus,address,measure3,2,20,data,6) && words_ok(data,6)));
    };
    if (exchange(bus,address,serial4,1,2,data,6) && words_ok(data,6)) {
      // Some SHT3x also answer 0x89 with valid CRCs: an SHT3x command settles it. On an SHT4x, 0x24 is a
      // 0.1 s heater pulse still busy at 20 ms; wait it out so the driver finds the sensor idle.
      if (sht3x()) return Family::SHT3X;
      bus.wait(150);
      return Family::SHT4X;
    }
    if (sht3x()) return Family::SHT3X;
  } else if (address == 0x76 || address == 0x77) {
    const uint8_t id[]{0xD0};
    if (exchange(bus,address,id,1,0,data,1)) {
      if (data[0] == 0x60) return Family::BME280;
      if (data[0] == 0x58) return Family::BMP280;
    }
  } else if (address == 0x23 || address == 0x5C) {
    // BH1750 has no chip ID. This verifies a compatible one-shot transaction,
    // not the manufacturer. Both 0 lux and saturation are valid responses.
    const uint8_t measure[]{0x20};
    if (exchange(bus,address,measure,1,180,data,2)) return Family::BH1750;
  } else if (address == 0x40) {
    const uint8_t reset[]{0xFE}, temp[]{0xF3}, rh[]{0xF5};
    if (!bus.write(address,reset,1)) return Family::NONE;
    bus.wait(15);
    if (exchange(bus,address,temp,1,85,data,3) && words_ok(data,3,0) &&
        exchange(bus,address,rh,1,50,data,3) && words_ok(data,3,0)) return Family::HT21;
  } else if (address == 0x38) {
    const uint8_t init20[]{0xBE,0x08,0x00}, init10[]{0xE1,0x08,0x00}, measure[]{0xAC,0x33,0x00};
    if (bus.write(address,init20,3)) {
      bus.wait(10);
      if (exchange(bus,address,measure,3,100,data,7) && (data[0] & 0xE8) == 0x08 &&
          crc8(data,6,0xFF) == data[6]) return Family::AHT20;
    }
    if (bus.write(address,init10,3)) {
      bus.wait(10);
      if (exchange(bus,address,measure,3,100,data,6) && (data[0] & 0xE8) == 0x08)
        return Family::AHT10;
    }
  }
  return Family::NONE;
}
}  // namespace clima
