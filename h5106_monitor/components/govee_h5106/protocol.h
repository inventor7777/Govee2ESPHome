#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace esphome { namespace govee_h5106 {
// Stock 9B01F04C/9B01F9F8: 55, pack-info, LE32 length, command, payload, sum8.
class Parser {
 public:
  void reset() { used_ = 0; resync_from_ = 0; }
  // A long RX gap may be a delayed tail or a lost packet: keep both possibilities.
  void resume_after_gap() { if (used_ && !resync_from_) resync_from_ = used_; }
  template<class F> void feed(uint8_t byte, F &&handle) {
    bytes_[used_++] = byte;
    while (used_) {
      if (bytes_[0] != 0x55 || (used_ > 1 && bytes_[1] != 1)) { discard_(1); continue; }
      if (used_ < 6) return;
      const uint32_t size = payload_size_(0);
      if (size > 3072) { discard_(1); continue; }
      const size_t total = size + 8;
      if (used_ >= total) {
        if (valid_(0, total)) {
          handle(bytes_[6], bytes_.data() + 7, size);
          discard_(total); resync_from_ = 0;
        } else {
          discard_(1);
        }
        continue;
      }
      if (resync_from_) {
        bool recovered = false;
        for (size_t start = resync_from_; start + 8 <= used_; start++) {
          if (bytes_[start] != 0x55 || bytes_[start + 1] != 1) continue;
          const uint32_t candidate_size = payload_size_(start);
          if (candidate_size > 3072 || candidate_size + 8 > used_ - start) continue;
          if (!valid_(start, candidate_size + 8)) continue;
          discard_(start); resync_from_ = 0; recovered = true; break;
        }
        if (recovered) continue;
      }
      return;
    }
  }
 private:
  uint32_t payload_size_(size_t start) const {
    return uint32_t(bytes_[start + 2]) | (uint32_t(bytes_[start + 3]) << 8) |
           (uint32_t(bytes_[start + 4]) << 16) | (uint32_t(bytes_[start + 5]) << 24);
  }
  bool valid_(size_t start, size_t total) const {
    uint8_t sum = 0;
    for (size_t i = start; i < start + total - 1; i++) sum += bytes_[i];
    return sum == bytes_[start + total - 1];
  }
  void discard_(size_t count) {
    used_ -= count;
    for (size_t i = 0; i < used_; i++) bytes_[i] = bytes_[i + count];
    if (resync_from_) resync_from_ = resync_from_ > count ? resync_from_ - count : 1;
  }
  std::array<uint8_t, 3080> bytes_{};
  size_t used_{0}, resync_from_{0};
};
inline uint16_t be16(const uint8_t *p) { return (uint16_t(p[0]) << 8) | p[1]; }
struct Readings { float temperature, humidity, pm25; };
inline bool decode_readings(const uint8_t *data, size_t size, Readings &out) {
  if (size < 20 || size % 20 != 0) return false;
  const uint16_t raw = be16(data);
  const int32_t signed_temp = raw < 0x8000 ? raw : int32_t(raw) - 65536;
  if (raw != 0xFFFF && (signed_temp < -3000 || signed_temp > 8000)) return false;
  out.temperature = raw == 0xFFFF ? NAN : signed_temp / 100.0f;
  const uint16_t humidity = be16(data + 9), pm25 = be16(data + 18);
  out.humidity = humidity <= 10000 ? humidity / 100.0f : NAN;
  out.pm25 = pm25 <= 1000 ? float(pm25) : NAN;
  return true;
}
// Stock 9B01FE84: sec,min,hour,day,month,LE16 full year,weekday (Monday=1).
inline std::array<uint8_t,8> calendar_payload(uint8_t second, uint8_t minute, uint8_t hour,
    uint8_t day, uint8_t month, uint16_t year, uint8_t sunday_one_weekday) {
  return {second, minute, hour, day, month, uint8_t(year), uint8_t(year >> 8),
          uint8_t(sunday_one_weekday == 1 ? 7 : sunday_one_weekday - 1)};
}
} }
