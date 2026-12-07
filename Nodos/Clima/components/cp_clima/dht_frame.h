#pragma once
#include <cstdint>

namespace clima {
enum class DhtModel : uint8_t { NONE, DHT11, DHT22 };
struct DhtReading {
  DhtModel model{DhtModel::NONE};
  float temperature{0}, humidity{0};
};
// The humidity high byte is 0..3 on DHT22 (tenths of %), and 5..95
// on the rated DHT11 range (integer %). Decode the frame, not a trial model.
inline DhtReading decode_dht(const uint8_t data[5]) {
  if (static_cast<uint8_t>(data[0]+data[1]+data[2]+data[3]) != data[4]) return {};
  DhtReading out;
  if (data[0] <= 3) {
    out.humidity = ((static_cast<uint16_t>(data[0]) << 8) | data[1]) / 10.0f;
    out.temperature = (((data[2] & 0x7F) << 8) | data[3]) / 10.0f;
    if (data[2] & 0x80) out.temperature = -out.temperature;
    if (out.humidity > 100 || out.temperature < -40 || out.temperature > 80) return {};
    // Known invalid DHT response; it must not announce a connected sensor.
    if (out.temperature == 0 && (out.humidity == 1 || out.humidity == 2)) return {};
    out.model = DhtModel::DHT22;
  } else {
    if (data[0] < 5 || data[0] > 95 || data[1] > 9 || (data[3] & 0x7F) > 9) return {};
    out.humidity = data[0] + data[1] / 10.0f;
    out.temperature = data[2] + (data[3] & 0x7F) / 10.0f;
    if (data[3] & 0x80) out.temperature = -out.temperature;
    if (out.temperature < -20 || out.temperature > 60 || out.humidity > 95) return {};
    out.model = DhtModel::DHT11;
  }
  // An all-zero frame is a disconnected/stuck bus, never a valid 0/0 sensor.
  if (out.temperature == 0 && out.humidity == 0) return {};
  return out;
}
}  // namespace clima
