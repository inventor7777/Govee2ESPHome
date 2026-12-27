#include "govee_h7122.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/log.h"
#include "esphome/core/alloc_helpers.h"
#include <cstring>

namespace esphome { namespace govee_h7122 {
static const char *const TAG = "govee_h7122";
static constexpr uint8_t CUSTOM_LEVELS[] = {1, 5, 16, 20, 23, 26, 30, 33, 36, 39, 42, 46, 50};
static const char *const PRESETS[] = {"Low", "Medium", "High", "Sleep", "Auto"};

void GoveeH7122::set_wifi_icon(uint8_t mode) {
  if (mode > 4) return;
  const uint8_t command = mode < 3 ? 0xF3 : 0xF4;
  const uint8_t value = mode < 3 ? mode : mode - 3;
  if (!tx_queue_.push(command, &value, 1))
    ESP_LOGW(TAG, "Wi-Fi icon command rejected: queue full");
}
void GoveeH7122::setup() {
  fan_->setup_restore();
  if (child_lock_) child_lock_->setup_restore();
  if (display_sleep_) display_sleep_->setup_restore();
  if (connected_) connected_->publish_state(false);
  auto request_versions = [this]() {
    if (mcu_firmware_version_ && !mcu_firmware_version_->has_state()) send_value(0xF7, 1);
    if (mcu_hardware_version_ && !mcu_hardware_version_->has_state()) send_value(0xF7, 2);
  };
  this->set_timeout("initial_mcu_versions", 2000, request_versions);
  this->set_interval("mcu_versions", 60000, request_versions);
  this->set_timeout("initial_query", 1000, [this]() { send(0xF0); send(0xF1); send(0x14); });
  this->set_interval("heartbeat", 1000, [this]() { send(0xF0); });

}
void GoveeH7122::update() { send(0xF1); send(0x14); }
void GoveeH7122::dump_config() {
  LOG_UPDATE_INTERVAL(this);
  ESP_LOGCONFIG(TAG, "Govee H7122: 9600 8N1; experimental MCU protocol");
  ESP_LOGCONFIG(TAG, "Presets: Low, Medium, High, Sleep, Auto; Custom speeds: 1-13; UART packet spacing: 150 ms");
}
void GoveeH7122::send(uint8_t command, const uint8_t *payload, size_t size) {
  if (!tx_queue_.push(command, payload, size)) {
    ESP_LOGW(TAG, "TX command %02X rejected: queue full or invalid payload", command);
    return;
  }
  // A pending control makes cached status unsafe to echo back to the MCU.
  if (command == 0x01 || command == 0x02 || command == 0x04 || command == 0x05 || command == 0x07 || command == 0x09 || command == 0x13) have_status_ = false;
}
void GoveeH7122::sync_network_status_() {
  if (!network_status_ || !(mcu_connected_ && status_[8] <= 1)) return;
  bool visible = status_[8] == 1;
#ifdef USE_WIFI
  if (wifi::global_wifi_component && wifi::global_wifi_component->is_disabled()) visible = false;
#endif
  const uint8_t mode = visible ? (network_status_->state ? 2 : 1) : 0;
  if (mode != network_status_sent_ && tx_queue_.push(0xF3, &mode, 1)) {
    network_status_sent_ = mode;
  }
}
void GoveeH7122::loop() {
  const uint32_t now = millis();
  const uint32_t idle = now - last_byte_;
  // shortcut: retain delayed RX tails for 10s until LibreTiny issue #419 is fixed.
  if (idle > 10000) parser_.reset();
  uint8_t byte;
  for (size_t n = 0; n < 256 && this->available(); n++) {
    if (!this->read_byte(&byte)) break;
    last_byte_ = millis();
    parser_.feed(byte, [this](uint8_t command, const uint8_t *data, size_t size) { handle_(command, data, size); });
  }
  if (mcu_connected_ && uint32_t(millis() - last_status_) >= 30000) {
    have_status_ = mcu_connected_ = false;
    if (connected_) connected_->publish_state(false);
    ESP_LOGW(TAG, "MCU full-status timeout");
  }
  if (have_status_ && status_[0] <= 1 && status_[1] >= 1 && status_[1] <= 4) {
    if (can_send(4)) fan_->restore_on_boot();
    if (!fan_->restore_pending()) {
      if (child_lock_) child_lock_->restore_on_boot();
      if (display_sleep_) display_sleep_->restore_on_boot();
    }
  }
  sync_network_status_();
  if (const auto *frame = tx_queue_.ready(millis())) {
    if (frame->data[2] == 0xF0) ESP_LOGV(TAG, "TX heartbeat");
    else ESP_LOGD(TAG, "TX %s", format_hex_pretty(frame->data.data(), frame->size).c_str());
    this->write_array(frame->data.data(), frame->size);
    tx_queue_.sent(millis());
  }
}
void GoveeH7122::handle_(uint8_t command, const uint8_t *data, size_t size) {
  if (command == 0xF0 && size == 1) { ESP_LOGV(TAG, "RX heartbeat %u", data[0]); return; }
  ESP_LOGD(TAG, "RX cmd=%02X len=%u data=%s", command, unsigned(size), format_hex_pretty(data, size).c_str());
  if (command == 0xF7 && size == 4) {
    if (data[0] == 1 && mcu_firmware_version_) mcu_firmware_version_->publish_state(mcu_version_text(data, size));
    if (data[0] == 2 && mcu_hardware_version_) mcu_hardware_version_->publish_state(mcu_version_text(data, size));
  } else if (command == 0xF1 && size == 0) {
    // Answer with the last real status, never an invented all-zero configuration.
    if (have_status_ && uint32_t(millis() - last_status_) < 30000) send(0xF2, status_.data(), status_.size());
  } else if (command == 0xF2 && size == status_.size()) {
    std::copy(data, data + size, status_.begin());
    if (!mcu_connected_ || millis() - last_status_ >= 30000) network_status_sent_ = 0xFF;
    have_status_ = mcu_connected_ = true;
    last_status_ = millis();
    if (connected_) connected_->publish_state(true);
    if (data[0] <= 1) fan_->state = data[0];
    fan_->report_mode(data[1], data[2]);
    fan_->publish_state();
    if (child_lock_ && data[6] <= 1) child_lock_->report_state(data[6]);
    if (display_sleep_ && data[8] <= 1) display_sleep_->report_state(!data[8]);
    if (pm25_) pm25_->publish_state(data[7]);
    if (air_quality_) {
      static const char *const LABELS[] = {"Excellent", "Good", "Moderate", "Poor"};
      air_quality_->publish_state(data[10] < 4 ? LABELS[data[10]] : "Unknown");
    }
    if (panel_timer_) {
      const char *timer = "Unknown";
      if (data[3] == 0) timer = "Off";
      else if (data[3] == 2) timer = "On";
      else if (data[3] == 1) {
        switch (data[4]) {
          case 0: timer = "On"; break;
          case 2: timer = "2H"; break;
          case 4: timer = "4H"; break;
          case 8: timer = "8H"; break;
        }
      }
      // Selected panel duration, never an estimated remaining time.
      panel_timer_->publish_state(timer);
    }
    if (filter_expired_) filter_expired_->publish_state((data[9] & 0x01) != 0);
    if (filter_warning_) filter_warning_->publish_state((data[9] & 0x02) != 0);
  } else if (command == 0x01 && size == 1 && data[0] <= 1) {
    status_[0] = data[0];
    fan_->state = data[0]; fan_->publish_state();
  } else if (command == 0x05 && size == 1 && data[0] <= 1) {
    status_[6] = data[0];
    if (child_lock_) child_lock_->report_state(data[0]);
  } else if (command == 0x07 && size == 1 && data[0] <= 1) {
    status_[8] = data[0];
    if (display_sleep_) display_sleep_->report_state(!data[0]);
  } else if (command == 0x14 && size == 1) {
    status_[7] = data[0];
    if (pm25_) pm25_->publish_state(data[0]);
  }
}
void PurifierFan::report_mode(uint8_t mode, uint8_t parameter) {
  if (mode == 1 && parameter >= 1 && parameter <= 3) {
    this->set_preset_mode_(PRESETS[parameter - 1]);
    this->speed = 0;
  } else if (mode == 4 || mode == 3) {
    this->set_preset_mode_(mode == 4 ? "Sleep" : "Auto");
    this->speed = 0;
  } else if (mode == 2) {
    this->clear_preset_mode_();
    this->speed = 0;
    for (uint8_t i = 0; i < 13; i++) {
      if (parameter == CUSTOM_LEVELS[i]) { this->speed = i + 1; break; }
    }
  }
}
void PurifierFan::restore_on_boot() {
  if (!boot_state_.has_value()) return;
  const auto saved = *boot_state_;
  boot_state_.reset();
  auto call = this->make_call();
  call.set_state(saved.state);
  const auto traits = this->get_traits();
  const auto &presets = traits.supported_preset_modes();
  // A simultaneous speed would clear the saved preset during FanCall validation.
  if (saved.preset_mode < presets.size()) call.set_preset_mode(presets[saved.preset_mode]);
  else call.set_speed(saved.speed);
  call.perform();
}
void PurifierFan::control(const fan::FanCall &call) {
  // An explicit user command supersedes a still-pending boot restore.
  boot_state_.reset();
  const bool power = call.get_state().has_value() && (!*call.get_state() || !this->state || !parent_->status_current());
  const bool preset = call.has_preset_mode() && call.get_preset_mode()[0] != '\0';
  const int speed = call.get_speed().value_or(0);
  const size_t mode_frames = preset ? 1 : (speed >= 1 && speed <= 13 ? 2 : 0);
  if (!parent_->can_send(1 + power + mode_frames)) { ESP_LOGW(TAG, "Fan command rejected: queue full"); return; }
  // Repeating Power On restarts the panel's startup animation during speed changes.
  if (power) parent_->send_value(0x01, *call.get_state());
  if (preset) {
    for (uint8_t i = 0; i < 5; i++) {
      if (strcmp(call.get_preset_mode(), PRESETS[i]) == 0) {
        parent_->send_value(0x02, i + 1);
        break;
      }
    }
  } else if (speed >= 1 && speed <= 13) {
    parent_->send_value(0x02, 6);
    parent_->send_value(0x09, CUSTOM_LEVELS[speed - 1]);
  }
  // State is published only when the MCU reports it; request confirmation.
  parent_->send(0xF1);
}
void PurifierSwitch::report_state(bool state) {
  reported_state_ = state;
  if (!boot_state_) publish_state(state);
}
void PurifierSwitch::restore_on_boot() {
  if (!boot_state_ || !reported_state_) return;
  const bool desired = *boot_state_;
  if (desired != *reported_state_ && !parent_->can_send(2)) return;
  boot_state_.reset();
  if (desired != *reported_state_) write_state(desired);
  else publish_state(desired);
}
void PurifierSwitch::write_state(bool state) {
  boot_state_.reset();
  if (!parent_->can_send(2)) return;
  parent_->send_value(command_, command_ == 0x07 ? !state : state);
  parent_->send(0xF1);
}
void GoveeH7122::reset_filter_life() {
  if (!can_send(2)) return;
  send(0x13);
  send(0xF1);
}
void GoveeH7122::send_timer_command(bool enabled) {
  if (!can_send(2)) return;
  // Enabling only lights the custom indicator; disabling cancels the MCU timer.
  send_value(0x04, enabled);
  send(0xF1);
}
} }
