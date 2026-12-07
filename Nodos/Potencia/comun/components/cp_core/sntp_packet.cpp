#include "sntp_packet.h"

#include <cstring>

namespace cp {

namespace {

// Offsets de RFC 4330 §4.
constexpr size_t kOffStratum = 1;
constexpr size_t kOffPoll = 2;
constexpr size_t kOffPrecision = 3;
constexpr size_t kOffRefId = 12;
constexpr size_t kOffReference = 16;
constexpr size_t kOffOriginate = 24;
constexpr size_t kOffReceive = 32;
constexpr size_t kOffTransmit = 40;

void put_u32(uint8_t *p, uint32_t v) {
  p[0] = static_cast<uint8_t>(v >> 24);
  p[1] = static_cast<uint8_t>(v >> 16);
  p[2] = static_cast<uint8_t>(v >> 8);
  p[3] = static_cast<uint8_t>(v);
}

uint32_t get_u32(const uint8_t *p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

void put_timestamp(uint8_t *p, int64_t unix_s, uint32_t millis_part) {
  // Los segundos NTP son de 32 bits y dan la vuelta en 2036 (era 1): se truncan a propósito.
  put_u32(p, static_cast<uint32_t>(unix_s + kNtpUnixOffset));
  put_u32(p + 4, static_cast<uint32_t>((static_cast<uint64_t>(millis_part % 1000U) << 32) / 1000U));
}

}  // namespace

bool sntp_parse_request(const uint8_t *buf, size_t len, SntpRequest &out) {
  if (buf == nullptr || len < kSntpPacketSize)
    return false;
  const uint8_t mode = buf[0] & 0x07;
  if (mode != 3)
    return false;
  out.version = static_cast<uint8_t>((buf[0] >> 3) & 0x07);
  out.poll = buf[kOffPoll];
  memcpy(out.transmit, buf + kOffTransmit, 8);
  return true;
}

void sntp_build_response(const SntpRequest &request, int64_t unix_s, uint32_t millis_part, uint8_t stratum,
                         uint8_t out[kSntpPacketSize]) {
  memset(out, 0, kSntpPacketSize);
  const uint8_t version = request.version >= 1 && request.version <= 4 ? request.version : 4;
  out[0] = static_cast<uint8_t>((version << 3) | 4);  // LI 0, modo 4 (servidor)
  out[kOffStratum] = stratum == 0 ? 1 : stratum;      // 0 sería Kiss-o'-Death
  out[kOffPoll] = request.poll;
  out[kOffPrecision] = static_cast<uint8_t>(-10);  // ~1 ms
  memcpy(out + kOffRefId, "CNPL", 4);
  put_timestamp(out + kOffReference, unix_s, millis_part);
  memcpy(out + kOffOriginate, request.transmit, 8);
  put_timestamp(out + kOffReceive, unix_s, millis_part);
  put_timestamp(out + kOffTransmit, unix_s, millis_part);
}

bool sntp_parse_response(const uint8_t *buf, size_t len, int64_t &unix_s, uint8_t &stratum) {
  if (buf == nullptr || len < kSntpPacketSize)
    return false;
  if ((buf[0] & 0x07) != 4 || (buf[0] >> 6) == 3 || buf[kOffStratum] == 0)
    return false;
  stratum = buf[kOffStratum];
  unix_s = static_cast<int64_t>(get_u32(buf + kOffTransmit)) - kNtpUnixOffset;
  return true;
}

void sntp_build_request(int64_t unix_s, uint8_t out[kSntpPacketSize]) {
  memset(out, 0, kSntpPacketSize);
  out[0] = 0x23;  // LI 0, VN 4, modo 3
  put_timestamp(out + kOffTransmit, unix_s, 0);
}

}  // namespace cp
