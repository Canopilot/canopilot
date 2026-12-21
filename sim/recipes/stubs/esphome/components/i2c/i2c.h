#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>
namespace esphome::i2c {
enum ErrorCode { ERROR_OK = 0, ERROR_UNKNOWN = 1 };
class I2CDevice {
 public:
  std::array<uint8_t, 8> registers{};
  std::vector<std::pair<uint8_t, uint16_t>> writes;
  int fail_read_reg = -1, fail_write_reg = -1;
  int fail_read_count = -1;  // -1: persistent; otherwise fail this many matching reads.
  bool lost_ack = false;  // the byte lands in the register but the master sees an error
  std::array<int, 8> reads{};
  ErrorCode read_register(uint8_t reg, uint8_t *data, size_t len) {
    ++reads[reg];
    if (reg == fail_read_reg && fail_read_count != 0) {
      if (fail_read_count > 0) --fail_read_count;
      return ERROR_UNKNOWN;
    }
    std::copy_n(registers.data() + reg, len, data);
    return ERROR_OK;
  }
  ErrorCode write_register(uint8_t reg, const uint8_t *data, size_t len) {
    if (reg == fail_write_reg) return ERROR_UNKNOWN;
    writes.emplace_back(reg, data[0] | (len == 2 ? uint16_t(data[1]) << 8 : 0));
    std::copy_n(data, len, registers.data() + reg);
    return lost_ack ? ERROR_UNKNOWN : ERROR_OK;
  }
 protected:
  uint8_t address_ = 0x20;
};
}
