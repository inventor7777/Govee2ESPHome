#pragma once
#include "model.h"
#include <cstdio>
#include <string>
#include <array>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <cmath>

namespace esphome { namespace govee_heater {
inline std::string mcu_version_text(const uint8_t *data, size_t size) {
  if (data == nullptr || size != 4) return {};
  char text[12];
  std::snprintf(text, sizeof(text), "%u.%02u.%02u", unsigned(data[1]), unsigned(data[2]), unsigned(data[3]));
  return text;
}
constexpr size_t MAX_PAYLOAD = 20;
inline uint16_t be16(const uint8_t *data) { return (uint16_t(data[0]) << 8) | data[1]; }
inline uint16_t timer_minutes(uint16_t word, const ModelConfig &model) {
  return model.model == Model::H7134 && !(word & 0x4000) ? 0 : word & model.timer_mask;
}
inline std::array<uint8_t, 2> encode_timer(uint16_t minutes, uint16_t previous, const ModelConfig &model) {
  const uint16_t word = model.model == Model::H7134 ? (minutes ? minutes | 0x4000 : previous & ~uint16_t(0x4000)) : minutes;
  return {{uint8_t(word >> 8), uint8_t(word)}};
}
inline bool valid_temperature(uint16_t raw) { return raw >= 1400 && raw <= 11300; }
inline float celsius(uint16_t raw) { return (raw / 100.0f - 32.0f) / 1.8f; }
inline bool valid_target(uint16_t raw, const ModelConfig &model) { return raw >= model.target_min && raw <= 8600; }
inline uint16_t target_raw(float temperature) { return std::lround((temperature * 1.8f + 32.0f) * 100.0f); }
inline bool valid_status(const uint8_t *data, size_t size, const ModelConfig &model) {
  return size == model.status_size && data[0] <= 1 && data[1] <= 5 && data[2] <= 4 &&
         ((model.model == Model::H7131 && be16(data + model.target) == 0) || valid_target(be16(data + model.target), model)) &&
         (be16(data + model.timer) & model.timer_mask) <= 1440 && be16(data + model.runtime) <= 1440;
}
inline bool can_run(bool have_status, uint32_t age, uint16_t temperature, uint8_t warnings, const ModelConfig &model) {
  return have_status && age < 15000 && valid_temperature(temperature) && (warnings & model.fault_mask) == 0;
}
inline uint8_t checksum(const uint8_t *data, size_t size) {
  uint8_t sum = 0;
  for (size_t i = 0; i < size; i++) sum += data[i];
  return sum;
}
inline size_t make_frame(uint8_t command, const uint8_t *payload, size_t size, uint8_t *out) {
  if (size > MAX_PAYLOAD || (size && payload == nullptr)) return 0;
  out[0] = 0x55; out[1] = 0x10; out[2] = command; out[3] = 0; out[4] = size;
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
  void set_interval(uint16_t interval) { interval_ = interval; }
  void discard_control() {
    size_t retained = 0;
    for (size_t i = 0; i < count_; ++i) {
      const auto &frame = frames_[(head_ + i) % frames_.size()];
      switch (frame.data[2]) {
        case 0x03:  // Swing
        case 0x04:  // Timer
        case 0x05:  // Child lock
        case 0x07:  // Display
        case 0xF3:
        case 0xF4:  // Wi-Fi icon
          frames_[(head_ + retained++) % frames_.size()] = frame;
          break;
      }
    }
    count_ = retained;
  }
  void push_off() {
    // OFF takes precedence over ancillary writes, even when the queue is full.
    head_ = (head_ + frames_.size() - 1) % frames_.size();
    auto &frame = frames_[head_];
    const uint8_t off = 0;
    frame.size = make_frame(0x01, &off, 1, frame.data.data());
    if (count_ < frames_.size()) ++count_;
  }
  bool push(uint8_t command, const uint8_t *payload, size_t size) {
    if (count_ == frames_.size()) return false;
    auto &frame = frames_[(head_ + count_) % frames_.size()];
    frame.size = make_frame(command, payload, size, frame.data.data());
    if (!frame.size) return false;
    ++count_;
    return true;
  }
  bool can_send(uint32_t now) const { return !sent_ || uint32_t(now - last_sent_) >= interval_; }
  bool empty() const { return count_ == 0; }
  const Frame *ready(uint32_t now) const {
    if (empty() || !can_send(now)) return nullptr;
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
  // Discarding queued commands must retain spacing from the last transmission.
  std::array<Frame, 10> frames_{};
  size_t head_{0}, count_{0};
  uint32_t last_sent_{0};
  bool sent_{false};
  uint16_t interval_{150};
};
class Parser {
 public:
  void reset() { used_ = 0; }
  template<typename Callback> void feed(uint8_t byte, Callback callback) {
    data_[used_++] = byte;
    while (used_) {
      if (data_[0] != 0xAA || (used_ > 1 && data_[1] != 0x10)) { discard_(); continue; }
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
