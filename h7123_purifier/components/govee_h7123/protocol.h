#pragma once
#include <cstdio>
#include <string>
#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>

namespace esphome { namespace govee_h7123 {
inline std::string mcu_version_text(const uint8_t *data, size_t size) {
  if (data == nullptr || size != 4) return {};
  char text[12];
  std::snprintf(text, sizeof(text), "%u.%02u.%02u", unsigned(data[1]), unsigned(data[2]), unsigned(data[3]));
  return text;
}
constexpr size_t MAX_PAYLOAD = 20;
inline uint16_t timer_minutes(uint8_t high, uint8_t low) {
  return (uint16_t(high & 0x7F) << 8) | low;
}
inline std::array<uint8_t, 2> encode_minutes(uint16_t minutes) {
  return {{uint8_t(minutes >> 8), uint8_t(minutes)}};
}
inline uint8_t checksum(const uint8_t *data, size_t size) {
  uint8_t sum = 0;
  for (size_t i = 0; i < size; i++) sum += data[i];
  return sum;
}
inline size_t make_frame(uint8_t command, const uint8_t *payload, size_t size, uint8_t *out) {
  if (size > MAX_PAYLOAD || (size && payload == nullptr)) return 0;
  out[0] = 0x55; out[1] = 0x12; out[2] = command; out[3] = 0; out[4] = size;
  if (size) std::copy(payload, payload + size, out + 5);
  out[size + 5] = checksum(out, size + 5);
  return size + 6;
}
struct Frame {
  std::array<uint8_t, MAX_PAYLOAD + 6> data{};
  size_t size{0};
};
class TxQueue {
 public:
  size_t free_slots() const { return frames_.size() - count_; }
  bool push(uint8_t command, const uint8_t *payload, size_t size) {
    if (count_ == frames_.size()) return false;
    auto &frame = frames_[(head_ + count_) % frames_.size()];
    frame.size = make_frame(command, payload, size, frame.data.data());
    if (!frame.size) return false;
    ++count_;
    return true;
  }
  const Frame *ready(uint32_t now) const {
    if (!count_ || (sent_ && uint32_t(now - last_sent_) < 100)) return nullptr;
    return &frames_[head_];
  }
  void sent(uint32_t now) {
    if (!count_) return;
    head_ = (head_ + 1) % frames_.size();
    --count_;
    last_sent_ = now;
    sent_ = true;
  }
 protected:
  // Stock firmware uses a ten-entry queue and a 100 ms delay after each packet.
  std::array<Frame, 10> frames_{};
  size_t head_{0}, count_{0};
  uint32_t last_sent_{0};
  bool sent_{false};
};
class Parser {
 public:
  void reset() { used_ = 0; }
  bool waiting_for_checksum() const {
    if (used_ < 5) return false;
    const size_t size = (size_t(data_[3]) << 8) | data_[4];
    return size <= MAX_PAYLOAD && used_ == size + 5;
  }
  template<typename Callback> void feed(uint8_t byte, Callback callback) {
    data_[used_++] = byte;
    while (used_) {
      if (data_[0] != 0xAA || (used_ > 1 && data_[1] != 0x12)) { discard_(); continue; }
      if (used_ < 5) return;
      const size_t size = (size_t(data_[3]) << 8) | data_[4];
      if (size > MAX_PAYLOAD) { discard_(); continue; }
      const size_t total = size + 6;
      if (used_ < total) return;
      if (checksum(data_.data(), total - 1) != data_[total - 1]) { discard_(); continue; }
      callback(data_[2], data_.data() + 5, size);
      used_ -= total;
      for (size_t i = 0; i < used_; i++) data_[i] = data_[i + total];
    }
  }
 protected:
  void discard_() {
    --used_;
    for (size_t i = 0; i < used_; i++) data_[i] = data_[i + 1];
  }
  std::array<uint8_t, MAX_PAYLOAD + 6> data_{};
  size_t used_{0};
};
} }
