#include "govee_h7123.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/log.h"
#include "esphome/core/alloc_helpers.h"
#include <cstring>
#include <cmath>

namespace esphome { namespace govee_h7123 {
static const char *const TAG = "govee_h7123";

void GoveeH7123::set_wifi_icon(uint8_t mode) {
  if (mode > 4) return;
  const uint8_t command = mode < 3 ? 0xF3 : 0xF4;
  const uint8_t value = mode < 3 ? mode : mode - 3;
  if (!tx_queue_.push(command, &value, 1))
    ESP_LOGW(TAG, "Wi-Fi icon command rejected: queue full");
}
void GoveeH7123::setup() {
  fan_->setup_restore();
  if (child_lock_) child_lock_->setup_restore();
  if (display_sleep_) display_sleep_->setup_restore();
  if (connected_) connected_->publish_state(false);
  auto request_coefficients = [this]() {
    for (uint8_t selector = 1; selector <= 6; selector++) {
      if (wear_coefficients_[selector - 1]) send_value(0x1D, selector);
    }
  };
  this->set_timeout("initial_wear_coefficients", 3000, request_coefficients);
  this->set_interval("wear_coefficients", 60000, request_coefficients);
  auto request_versions = [this]() {
    if (mcu_firmware_version_ && !mcu_firmware_version_->has_state()) send_value(0xF7, 1);
    if (mcu_hardware_version_ && !mcu_hardware_version_->has_state()) send_value(0xF7, 2);
  };
  this->set_timeout("initial_mcu_versions", 2000, request_versions);
  this->set_interval("mcu_versions", 60000, request_versions);
  this->set_timeout("initial_query", 1000, [this]() { send_value(0xF0, 0); send(0xF1); send(0x14); send(0x11); });
  this->set_interval("heartbeat", 1000, [this]() { send_value(0xF0, 0); });

  if (filter_use_counter_) {
    auto query = [this]() { send(0x15); };
    this->set_timeout("initial_filter_use", 4000, query);
    this->set_interval("filter_use", 60000, query);
  }
}
void GoveeH7123::update() { send(0xF1); send(0x14); send(0x11); }
void GoveeH7123::dump_config() {
  LOG_UPDATE_INTERVAL(this);
  ESP_LOGCONFIG(TAG, "Govee H7123: 9600 8N1; experimental MCU protocol");
  ESP_LOGCONFIG(TAG, "Presets: Low, Medium, High, Sleep, Auto; Custom speeds: 1-15; UART packet spacing: 100 ms");
}
void GoveeH7123::send(uint8_t command, const uint8_t *payload, size_t size) {
  if (!tx_queue_.push(command, payload, size)) {
    ESP_LOGW(TAG, "TX command %02X rejected: queue full or invalid payload", command);
    return;
  }
  if (command == 0x01 || command == 0x02) auto_output_ = 0xFF;
  if (command == 0x01 || command == 0x02 || command == 0x04 || command == 0x05 || command == 0x07 || command == 0x09)
    have_status_ = false;
}
void GoveeH7123::sync_network_status_() {
  if (!network_status_ || !(mcu_connected_)) return;
  bool visible = status_[0] == 1 && (status_[6] & 0xC0);
#ifdef USE_WIFI
  if (wifi::global_wifi_component && wifi::global_wifi_component->is_disabled()) visible = false;
#endif
  const uint8_t mode = visible ? (network_status_->state ? 2 : 1) : 0;
  if (mode != network_status_sent_ && tx_queue_.push(0xF3, &mode, 1)) {
    network_status_sent_ = mode;
  }
}
void GoveeH7123::loop() {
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
    auto_output_ = 0xFF;
    if (connected_) connected_->publish_state(false);
    ESP_LOGW(TAG, "MCU full-status timeout");
  }
  if (have_status_ && status_[0] <= 1 && status_[1] >= 1 && status_[1] <= 6) {
    if (can_send(4)) fan_->restore_on_boot();
    if (!fan_->restore_pending()) {
      if (child_lock_) child_lock_->restore_on_boot();
      if (display_sleep_) display_sleep_->restore_on_boot();
    }
  }
  update_auto_();
  sync_network_status_();
  if (const auto *frame = tx_queue_.ready(millis())) {
    if (frame->data[2] == 0xF0) ESP_LOGV(TAG, "TX heartbeat");
    else ESP_LOGD(TAG, "TX %s", format_hex_pretty(frame->data.data(), frame->size).c_str());
    this->write_array(frame->data.data(), frame->size);
    tx_queue_.sent(millis());
  }
}
void GoveeH7123::update_auto_() {
  if (!have_status_ || fan_->restore_pending()) return;
  if (status_[0] != 1 || status_[1] != 5) {
    auto_output_ = 0xFF;
    return;
  }
  const int requested = auto_mode_output_ ? auto_mode_output_(status_[9]) : 0;
  if (requested < 1 || requested > 4) return;
  const uint8_t output = requested;
  if (output == auto_output_) return;
  const uint8_t payload[] = {1, output};
  if (tx_queue_.push(0x09, payload, sizeof(payload))) {
    auto_output_ = output;
    ESP_LOGD(TAG, "Auto category %u -> output %u", status_[9], output);
  }
}
void GoveeH7123::handle_(uint8_t command, const uint8_t *data, size_t size) {
  if (command == 0xF0 && size == 1) { ESP_LOGV(TAG, "RX heartbeat %u", data[0]); return; }
  ESP_LOGD(TAG, "RX cmd=%02X len=%u data=%s", command, unsigned(size), format_hex_pretty(data, size).c_str());
  if ((command == 0x1C || command == 0x1D) && size == 3 && data[0] >= 1 && data[0] <= 6) {
    const uint16_t value = (uint16_t(data[1]) << 8) | data[2];
    auto *entity = wear_coefficients_[data[0] - 1];
    if (entity && value <= 250) entity->publish_state(value);
  } else if (command == 0xF7 && size == 4) {
    if (data[0] == 1 && mcu_firmware_version_) mcu_firmware_version_->publish_state(mcu_version_text(data, size));
    if (data[0] == 2 && mcu_hardware_version_) mcu_hardware_version_->publish_state(mcu_version_text(data, size));
  } else if (command == 0xF1 && size == 0) {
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
    if (child_lock_ && data[3] <= 1) child_lock_->report_state(data[3]);
    if (display_sleep_) display_sleep_->report_state((data[6] & 0x80) == 0);
    if (display_temporarily_awake_) display_temporarily_awake_->publish_state((data[6] & 0x40) != 0);
    if (pm25_) pm25_->publish_state((uint16_t(data[7]) << 8) | data[8]);
    if (air_quality_) {
      static const char *const LABELS[] = {"Excellent", "Good", "Moderate", "Poor", "Preprocessing"};
      air_quality_->publish_state(data[9] < 5 ? LABELS[data[9]] : "Unknown");
    }
    if (filter_life_ && data[10] <= 100) filter_life_->publish_state(data[10]);
    if (panel_interaction_ && (data[11] & 0x80)) panel_interaction_->trigger("interaction");
    if (filter_expired_) filter_expired_->publish_state((data[11] & 0x01) != 0);
    if (filter_warning_) filter_warning_->publish_state((data[11] & 0x02) != 0);
    report_timer_(data[4], data[5]);
  } else if (command == 0x04 && size == 2) {
    report_timer_(data[0], data[1]);
  } else if (command == 0x01 && size == 1 && data[0] <= 1) {
    status_[0] = data[0];
    fan_->state = data[0]; fan_->publish_state();
  } else if (command == 0x02 && size == 1 && data[0] >= 1 && data[0] <= 6) {
    status_[1] = data[0];
    fan_->report_mode(data[0], status_[2]); fan_->publish_state();
  } else if (command == 0x09 && size == 2 && data[0] == 2 && data[1] <= 15) {
    status_[2] = data[1];
    if (status_[1] == 6) {
      fan_->report_mode(6, data[1]);
      fan_->publish_state();
    }
  } else if (command == 0x05 && size == 1 && data[0] <= 1) {
    status_[3] = data[0];
    if (child_lock_) child_lock_->report_state(data[0]);
  } else if (command == 0x07 && size == 1 && data[0] <= 1) {
    // The acknowledgement reports the desired setting, not actual visibility.
    status_[6] = (status_[6] & 0x7F) | (data[0] ? 0x80 : 0);
    if (display_sleep_) display_sleep_->report_state(!data[0]);
  } else if (command == 0x14 && size == 2) {
    const uint16_t value = (uint16_t(data[0]) << 8) | data[1];
    if (value < 1000 && pm25_) pm25_->publish_state(value);
  } else if (command == 0x16 && size == 4) {
    const uint32_t value = (uint32_t(data[0]) << 24) | (uint32_t(data[1]) << 16) |
                           (uint32_t(data[2]) << 8) | data[3];
    if (filter_use_counter_) filter_use_counter_->publish_state(value);
  } else if (command == 0x11 && size == 1 && data[0] <= 100) {
    if (filter_life_) filter_life_->publish_state(data[0]);
  }
}
void PurifierFan::report_mode(uint8_t mode, uint8_t custom_speed) {
  static const char *const PRESETS[] = {"Low", "Medium", "High", "Sleep", "Auto"};
  if (mode >= 1 && mode <= 5) {
    this->set_preset_mode_(PRESETS[mode - 1]);
    // Presets do not report a corresponding Custom level.
    this->speed = 0;
  } else if (mode == 6) {
    this->clear_preset_mode_();
    if (custom_speed <= 15) this->speed = custom_speed;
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
  const bool power = call.get_state().has_value();
  const bool preset = call.has_preset_mode() && call.get_preset_mode()[0] != '\0';
  const int speed = call.get_speed().value_or(0);
  const size_t mode_frames = preset ? 1 : (speed >= 1 && speed <= 15 ? 2 : 0);
  if (!parent_->can_send(1 + power + mode_frames)) { ESP_LOGW(TAG, "Fan command rejected: queue full"); return; }
  if (call.get_state().has_value()) parent_->send_value(0x01, *call.get_state());
  if (call.has_preset_mode() && call.get_preset_mode()[0] != '\0') {
    static const char *const PRESETS[] = {"Low", "Medium", "High", "Sleep", "Auto"};
    for (uint8_t i = 0; i < 5; i++) {
      if (strcmp(call.get_preset_mode(), PRESETS[i]) == 0) {
        parent_->send_value(0x02, i + 1);
        break;
      }
    }
  } else if (call.get_speed().has_value()) {
    const int speed = *call.get_speed();
    if (speed >= 1 && speed <= 15) {
      const uint8_t payload[] = {2, static_cast<uint8_t>(speed)};
      parent_->send_value(0x02, 6);
      parent_->send(0x09, payload, sizeof(payload));
    }
  }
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
void WearCoefficient::control(float value) {
  if (selector_ < 1 || selector_ > 6 || !std::isfinite(value) || value < 0 || value > 250 || value != std::floor(value)) return;
  if (!parent_->can_send(2)) return;
  const uint16_t coefficient = static_cast<uint16_t>(value);
  const uint8_t payload[] = {selector_, uint8_t(coefficient >> 8), uint8_t(coefficient)};
  parent_->send(0x1C, payload, sizeof(payload));
  parent_->send_value(0x1D, selector_);
}
void ShutdownTimer::control(float minutes) {
  if (!std::isfinite(minutes) || minutes < 0 || minutes > 1440 || minutes != std::floor(minutes)) return;
  parent_->set_timer(static_cast<uint16_t>(minutes));
}
void GoveeH7123::report_timer_(uint8_t high, uint8_t low) {
  // Bit 7 distinguishes timer handling paths; it is not an active/off flag.
  const uint16_t minutes = timer_minutes(high, low);
  if (minutes > 1440 || !can_send(2)) return;
  status_[4] = high;
  status_[5] = low;
  if (shutdown_timer_) shutdown_timer_->publish_state(minutes);
}
void GoveeH7123::reset_filter_life() {
  if (!can_send(3)) return;
  send_value(0x13, 0);
  send(0x11);
  send(0xF1);
}

void GoveeH7123::set_timer(uint16_t minutes) {
  if (minutes > 1440 || !can_send(2)) return;
  const auto payload = encode_minutes(minutes);
  send(0x04, payload.data(), payload.size());
  send(0xF1);
}
} }
