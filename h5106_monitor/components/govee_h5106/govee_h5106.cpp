#include "govee_h5106.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/log.h"
#include "esphome/core/alloc_helpers.h"
#include <cmath>
#include <algorithm>

namespace esphome { namespace govee_h5106 {
static const char *const TAG = "govee_h5106";
void ProfileSwitch::write_state(bool value) {
  const uint8_t byte = value;
  parent_->change_profile(index_, &byte, 1);
}
void ProfileBrightness::control(float value) {
  if (!std::isfinite(value) || value < 1 || value > 7 || value != int(value)) return;
  const uint8_t byte = value;
  parent_->change_profile(index_, &byte, 1);
}
void ProfileTime::control(const datetime::TimeCall &call) {
  if (call.get_second().value_or(0) != 0) return;
  const uint8_t bytes[] = {call.get_hour().value_or(parent_->profile_value(index_)),
                           call.get_minute().value_or(parent_->profile_value(index_ + 1))};
  if (bytes[0] > 23 || bytes[1] > 59) return;
  parent_->change_profile(index_, bytes, 2);
}
void GoveeH5106::set_display_setting(uint8_t command, uint8_t value) {
  if (value > 1 || (command != 0x02 && command != 0x17 && command != 0x12)) return;
  std::array<uint8_t, 20> data{};
  data[0] = 0x33; data[1] = command; data[2] = value;
  for (size_t i = 0; i < 19; i++) data[19] ^= data[i];
  send(0x83, data.data(), data.size());
}
void GoveeH5106::set_wifi_icon(uint8_t mode) {
  if (mode > 2) return;
  send(0xAC, &mode, 1);
}
void GoveeH5106::setup() {
  if (connected_) connected_->publish_state(false);
  if (clock_) {
    clock_->add_on_time_sync_callback([this]() {
      if (have_status_) clock_sync_ = ClockSync::FULL;
    });
  }
  set_timeout("initial_status", 1000, [this]() { update(); });
}
void GoveeH5106::dump_config() {
  LOG_UPDATE_INTERVAL(this);
  ESP_LOGCONFIG(TAG, "Govee H5106: UART0 PA14/PA13, 115200 8N1; experimental");
}
bool GoveeH5106::send(uint8_t command, const uint8_t *data, size_t size) {
  if (size > 20 || (size && !data) || queue_.size() >= 10) {
    ESP_LOGW(TAG, "TX %02X rejected: payload or queue limit", command);
    return false;
  }
  Frame frame;
  frame.data[0] = 0x55; frame.data[1] = 1; frame.data[2] = size; frame.data[6] = command;
  for (size_t i = 0; i < size; i++) frame.data[7 + i] = data[i];
  uint8_t sum = 0;
  for (size_t i = 0; i < size + 7; i++) sum += frame.data[i];
  frame.data[size + 7] = sum; frame.size = size + 8;
  queue_.push_back(frame);
  return true;
}
void GoveeH5106::update() {
  if (queue_.size() > (have_identity_ ? 9U : 8U)) return;
  if (!have_identity_) send(0x81);
  send(0x82);
}
void GoveeH5106::expire_() {
  have_status_ = false;
  if (connected_) connected_->publish_state(false);
  if (temperature_) temperature_->publish_state(NAN);
  if (humidity_) humidity_->publish_state(NAN);
  if (pm25_) pm25_->publish_state(NAN);
  ESP_LOGW(TAG, "MCU status timeout");
}
void GoveeH5106::sync_network_status_() {
  if (!network_status_ || !(have_status_ || icon_requested_)) return;
  bool visible = true;
#ifdef USE_WIFI
  if (wifi::global_wifi_component && wifi::global_wifi_component->is_disabled()) visible = false;
#endif
  const uint8_t mode = visible ? (network_status_->state ? 2 : 1) : 0;
  if (mode != network_status_sent_ && send(0xAC, &mode, 1)) {
    network_status_sent_ = mode;
    icon_requested_ = false;
  }
}
void GoveeH5106::loop() {
  // Preserve delayed tails; after a gap, allow recovery at a checksum-valid new frame.
  const uint32_t idle = millis() - last_byte_;
  if (idle > 10000) parser_.reset();
  else if (idle > 500) parser_.resume_after_gap();
  uint8_t byte;
  for (size_t i = 0; i < 512 && available(); i++) {
    if (!read_byte(&byte)) break;
    last_byte_ = millis();
    parser_.feed(byte, [this](uint8_t command, const uint8_t *data, size_t size) { handle_(command, data, size); });
  }
  const uint32_t now = millis();
  if (profile_inflight_ && uint32_t(now - profile_sent_at_) >= 5000) {
    profile_inflight_ = false;
    ESP_LOGW(TAG, "Display profile write not confirmed; waiting for fresh status");
    have_profile_ = false;
    pending_mask_ = 0;
    update();
  }
  send_profiles_();
  if (have_status_ && uint32_t(now - last_status_) >= 30000) expire_();
  sync_clock_();
  sync_network_status_();
  if (!queue_.empty() && uint32_t(now - last_tx_) >= 150) {
    const auto &frame = queue_.front();
    ESP_LOGD(TAG, "TX %s", format_hex_pretty(frame.data.data(), frame.size).c_str());
    write_array(frame.data.data(), frame.size);
    queue_.pop_front(); last_tx_ = now;
  }
}
void GoveeH5106::readings_(const uint8_t *data, size_t size) {
  Readings readings;
  if (!decode_readings(data, size, readings)) {
    ESP_LOGW(TAG, "Sensor record rejected: len=%u data=%s", unsigned(size), format_hex_pretty(data, size).c_str());
    return;
  }
  if (!std::isfinite(readings.temperature) || !std::isfinite(readings.humidity) || !std::isfinite(readings.pm25)) {
    ESP_LOGW(TAG, "Sensor values unavailable: temperature=%04X humidity=%04X pm25=%04X",
             unsigned(be16(data)), unsigned(be16(data + 9)), unsigned(be16(data + 18)));
  }
  if (temperature_) temperature_->publish_state(readings.temperature);
  if (humidity_) humidity_->publish_state(readings.humidity);
  if (pm25_) pm25_->publish_state(readings.pm25);
}
void GoveeH5106::handle_(uint8_t command, const uint8_t *data, size_t size) {
  ESP_LOGD(TAG, "RX cmd=%02X len=%u data=%s", command, unsigned(size), format_hex_pretty(data, size).c_str());
  if (command == 0xCF && size >= 1) {
    // Stock 9B01F04C acknowledges companion BLE configuration with AF01.
    const size_t required = data[0] == 1 ? 4 : data[0] == 2 ? 6 : data[0] == 3 ? 7 : 0;
    if (required && size >= required) {
      const uint8_t accepted = 1;
      send(0xAF, &accepted, 1);
    }
  } else if (command == 0xC0 && size >= 44) {
    // Stock SetAck clears its pending request locally; it does not send another81.
    have_identity_ = true;
  } else if (command == 0xC1 && size >= 13 && data[0] >= 13 && data[0] <= size && (size - data[0]) % 20 == 0) {
    if (!have_status_ || millis() - last_status_ >= 30000) network_status_sent_ = 0xFF;
    if (!have_status_ && clock_) clock_sync_ = ClockSync::FULL;
    have_status_ = true; last_status_ = millis();
    if (connected_) connected_->publish_state(true);
    readings_(data + data[0], size - data[0]);
    profiles_(data + data[0], size - data[0]);
  } else if (command == 0xCC && network_status_) {
    network_status_sent_ = 0xFF;
    icon_requested_ = true;
  } else if (command == 0xCA && clock_) {
    if (clock_sync_ == ClockSync::NONE) clock_sync_ = ClockSync::CALENDAR;
  } else if (command == 0x63 && size >= 20) {
    // Unlike C1, this passthrough also carries command/configuration records.
    const uint16_t tag = be16(data);
    if (data[0] != 0x33 && tag != 0 && tag != 3 && !(tag >= 0x100 && tag <= 0x103)) readings_(data, size);
  }
}
bool GoveeH5106::change_profile(size_t index, const uint8_t *data, size_t size) {
  if (!have_profile_ || uint32_t(millis() - last_profile_) >= 30000 || !data ||
      index >= 12 || size == 0 || size > 12 - index) {
    ESP_LOGW(TAG, "Display edit rejected: fresh complete profile required");
    return false;
  }
  auto candidate = profile_;
  for (size_t i = 0; i < 12; i++) if (pending_mask_ & (1U << i)) candidate[i] = pending_[i];
  for (size_t i = 0; i < size; i++) candidate[index + i] = data[i];
  for (size_t offset : {0U, 6U}) {
    if (candidate[offset] > 23 || candidate[offset + 1] > 59 || candidate[offset + 2] > 23 ||
        candidate[offset + 3] > 59 || candidate[offset + 4] < 1 || candidate[offset + 4] > 7 || candidate[offset + 5] > 1) return false;
  }
  for (size_t i = 0; i < size; i++) { pending_[index + i] = data[i]; pending_mask_ |= 1U << (index + i); }
  return true;
}
void GoveeH5106::send_profiles_() {
  if (!pending_mask_ || profile_inflight_ || !have_profile_ || queue_.size() > 8) return;
  if (uint32_t(millis() - last_profile_) >= 30000) { pending_mask_ = 0; return; }
  sent_profile_ = profile_;
  for (size_t i = 0; i < 12; i++) if (pending_mask_ & (1U << i)) sent_profile_[i] = pending_[i];
  std::array<uint8_t, 20> data{};
  data[0] = 0x33; data[1] = 0x19;
  std::copy(sent_profile_.begin(), sent_profile_.end(), data.begin() + 2);
  for (size_t i = 0; i < 19; i++) data[19] ^= data[i];
  // Reserve the write and its readback together; edits arriving in flight stay pending.
  send(0x83, data.data(), data.size()); send(0x82);
  pending_mask_ = 0; profile_inflight_ = true; profile_sent_at_ = millis();
}
void GoveeH5106::profiles_(const uint8_t *data, size_t size) {
  if (size < 60) return;
  std::array<uint8_t, 12> received{};
  std::copy(data + 29, data + 41, received.begin());
  for (size_t offset : {0U, 6U}) {
    if (received[offset] > 23 || received[offset + 1] > 59 || received[offset + 2] > 23 ||
        received[offset + 3] > 59 || received[offset + 4] < 1 || received[offset + 4] > 7 || received[offset + 5] > 1) return;
  }
  profile_ = received; have_profile_ = true; last_profile_ = millis();
  if (profile_inflight_) {
    if (received != sent_profile_) return;
    profile_inflight_ = false;
  }
  publish_profiles_();
}
void GoveeH5106::publish_profiles_() {
  for (size_t i = 0; i < 2; i++) {
    if (profile_switches_[i]) profile_switches_[i]->publish_state(profile_[i * 6 + 5]);
    if (profile_brightness_[i]) profile_brightness_[i]->publish_state(profile_[i * 6 + 4]);
    for (size_t j = 0; j < 2; j++) if (profile_times_[i * 2 + j])
      profile_times_[i * 2 + j]->publish_time(profile_[i * 6 + j * 2], profile_[i * 6 + j * 2 + 1]);
  }
}
void GoveeH5106::sync_clock_() {
  if (clock_sync_ == ClockSync::NONE) return;
  const bool full_sync = clock_sync_ == ClockSync::FULL;
  // Leave the request pending until the clock is valid and there is queue space.
  if (queue_.size() > (full_sync ? 8U : 9U)) return;
  const auto now = clock_->now();
  if (!now.is_valid() || uint64_t(now.timestamp) > UINT32_MAX) return;

  const auto data = calendar_payload(now.second, now.minute, now.hour, now.day_of_month, now.month, now.year, now.day_of_week);
  send(0xAA, data.data(), data.size());
  clock_sync_ = ClockSync::NONE;
  if (!full_sync) return;

  const uint32_t epoch = now.timestamp;
  auto utc = now;
  utc.recalc_timestamp_utc(false);
  const int offset = (int64_t(utc.timestamp) - int64_t(now.timestamp)) / 60;
  const uint8_t stamp[] = {uint8_t(epoch), uint8_t(epoch >> 8), uint8_t(epoch >> 16), uint8_t(epoch >> 24),
                           uint8_t(offset / 60), uint8_t(offset % 60)};
  send(0x23, stamp, sizeof(stamp));
}
} }
