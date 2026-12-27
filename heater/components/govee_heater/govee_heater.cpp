#include "govee_heater.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/log.h"
#include "esphome/core/alloc_helpers.h"
#include <cmath>

namespace esphome { namespace govee_heater {
static const char *const TAG = "govee_heater";
void GoveeHeater::set_wifi_icon(uint8_t mode) {
  if (mode > 4) return;
  const uint8_t command = mode < 3 ? 0xF3 : 0xF4;
  const uint8_t value = mode < 3 ? mode : mode - 3;
  if (!queue_.push(command, &value, 1))
    ESP_LOGW(TAG, "Wi-Fi icon command rejected: queue full");
}
void GoveeHeater::set_auto_reflect_temperature(float temperature_c) {
  if (!(temperature_c >= -10.0f && temperature_c <= 45.0f)) {
    clear_auto_reflect_temperature();
    return;
  }
  auto_reflect_updated_ = millis();
  if (temperature_c == auto_reflect_temperature_) return;
  auto_reflect_temperature_ = temperature_c;
  if (auto_reflect_active_) auto_reflect_active_->publish_state(true);
  if (model_->model == Model::H7134)
    panel_temperature_ = uint16_t(std::lround(temperature_c * 1.8f + 32.0f) * 100);
  publish_control_temperature_();
}
void GoveeHeater::clear_auto_reflect_temperature() {
  if (!std::isfinite(auto_reflect_temperature_)) return;
  auto_reflect_temperature_ = NAN;
  if (auto_reflect_active_) auto_reflect_active_->publish_state(false);
  panel_temperature_ = 0;
  publish_control_temperature_();
}
void GoveeHeater::publish_control_temperature_() {
  if (control_temperature_) control_temperature_->publish_state(control_temperature());
}
void GoveeHeater::setup() {
  if (auto_reflect_active_) auto_reflect_active_->publish_state(false);
  // Load the main climate state before the internal thermostat publishes on boot.
  if (climate_) {
    climate_->setup_restore();
    this->set_interval("auto_output", 1000, [this]() {
      if (climate_->fan_mode.value_or(climate::CLIMATE_FAN_AUTO) == climate::CLIMATE_FAN_AUTO)
        climate_->apply_thermostat();
    });
  }
  for (auto *entity : switches_)
    if (entity) entity->setup_restore();
  auto request_versions = [this]() {
    if (mcu_firmware_version_ && !mcu_firmware_version_->has_state()) value_(0xF7, 1);
  };
  this->set_timeout("initial_mcu_versions", 2000, request_versions);
  this->set_interval("mcu_versions", 60000, request_versions);
  publish_fault_();
  last_status_ = millis();
  this->set_timeout("initial_query", 1000, [this]() { send_(0xF1); });
  this->set_interval("heartbeat", 1000, [this]() { value_(0xF0, heartbeat_++); });

}
void GoveeHeater::update() { send_(0xF1); send_(0x16); }
void GoveeHeater::dump_config() {
  LOG_UPDATE_INTERVAL(this);
  ESP_LOGCONFIG(TAG, "Govee %s: native thermostat, panel target sync, UART 09 output", model_->name);
  ESP_LOGCONFIG(TAG, "Heating requires valid temperature, recent full status and no reported fault");
}
bool GoveeHeater::allowed_() const {
  return can_run(have_status_, millis() - last_status_, be16(status_.data() + model_->temperature), status_[model_->warnings], *model_);
}
bool GoveeHeater::send_(uint8_t command, const uint8_t *data, size_t size) {
  if (queue_.push(command, data, size)) return true;
  ESP_LOGW(TAG, "TX %02X rejected: queue full/invalid payload", command);
  return false;
}
void GoveeHeater::release_control_() {
  queue_.discard_control();
  pending_power_ = pending_mode_ = -1;
  pending_target_ = -1;
  run_mode_ = auto_output_ = -1;
}
void GoveeHeater::stop() {
  run_mode_ = auto_output_ = -1;
  if (climate_) climate_->auto_heat_level_ = 0;
  // Repeated OFF commands restart the MCU's fan cooldown.
  if (stop_requested_) return;
  // Discard queued starts before a stop; retain the spacing from the last packet.
  queue_.discard_control();
  queue_.push_off();
  stop_requested_ = true;
}
void GoveeHeater::on_shutdown() {
  uint8_t frame[7], off = 0;
  const size_t size = make_frame(0x01, &off, 1, frame);
  this->write_array(frame, size);
  this->flush();
}
void GoveeHeater::start_(uint8_t mode) {
  if (!allowed_()) { ESP_LOGW(TAG, "Start blocked: missing/stale temperature or MCU fault"); return; }
  if (run_mode_ == mode && !stop_requested_) return;
  release_control_();
  stop_requested_ = false;
  run_mode_ = mode;
  if (!value_(0x02, mode) ||
      (model_->model == Model::H7134 && mode == model_->fan_mode && !value_(0x09, 1)) ||
      !value_(0x01, 1)) {
    stop();
    return;
  }
  send_(0xF1);
}
void GoveeHeater::start_heating() { start_(level_); }
void GoveeHeater::start_fan() { start_(model_->fan_mode); }
void GoveeHeater::thermostat_heat() {
  if (climate_) climate_->apply_thermostat();
  else start_heating();
}
void GoveeHeater::thermostat_fan() {
  if (climate_) climate_->apply_thermostat();
  else start_fan();
}
void GoveeHeater::thermostat_stop() {
  if (climate_) climate_->apply_thermostat();
  else stop();
}
void GoveeHeater::auto_control_(uint16_t target, uint8_t output) {
  if (!valid_target(target, *model_) || output > 4 || !allowed_()) { stop(); return; }
  // Do not send an old heat or fan request after changing to a different action.
  const auto fan_output = model_->auto_fan_output;
  if (auto_output_ > 0 && (output == 0 || (output == fan_output) != (auto_output_ == fan_output))) {
    queue_.discard_control();
    pending_power_ = pending_mode_ = -1;
    pending_target_ = -1;
    auto_target_ = be16(status_.data() + model_->target);
    auto_output_ = -1;
    if (status_[1] != model_->auto_mode || !status_[0]) run_mode_ = -1;
  }
  const bool entering = run_mode_ != model_->auto_mode || stop_requested_;
  const bool power_on = stop_requested_ || !status_[0];
  if (entering) {
    release_control_();
    stop_requested_ = false;
    run_mode_ = model_->auto_mode;
    auto_target_ = be16(status_.data() + model_->target);
    if (!value_(0x02, model_->auto_mode)) { stop(); return; }
  }
  if (target != auto_target_) {
    const uint8_t data[] = {uint8_t(target >> 8), uint8_t(target)};
    if (!send_(0x15, data, 2)) { stop(); return; }
    auto_target_ = target;
  }
  // Explicit zero output on entry avoids retaining a previous manual heat level.
  if (entering && !value_(0x09, 0)) { stop(); return; }
  if (entering && power_on && !value_(0x01, 1)) { stop(); return; }
  if ((entering && output != 0) || (!entering && output != auto_output_)) {
    if (!value_(0x09, output)) { stop(); return; }
  }
  auto_output_ = output;
}
void GoveeHeater::set_level(uint8_t level) {
  if (level < 1 || level > 3) return;
  level_ = level;
  if (allowed_() && status_[0] && status_[1] >= 1 && status_[1] <= 3 && !stop_requested_)
    value_(0x02, level);
}
void GoveeHeater::control_switch(uint8_t command, bool state) {
  if (command == 3 || command == 5 || command == 7)
    value_(command, command == 7 && model_->model == Model::H7134 ? !state : state);
  send_(0xF1);
}
void GoveeHeater::set_timer(uint16_t minutes) {
  if (minutes > 1440 || minutes % model_->timer_step != 0 || !have_status_ || millis() - last_status_ >= 15000) return;
  const auto data = encode_timer(minutes, be16(status_.data() + model_->timer), *model_);
  send_(0x04, data.data(), data.size());
  send_(0xF1);
}
void GoveeHeater::publish_fault_() {
  const bool connected = have_status_ && millis() - last_status_ < 15000;
  if (connected_) connected_->publish_state(connected);
  if (fault_) fault_->publish_state(!allowed_());
  if (climate_) climate_->feedback(false, false);
}
void GoveeHeater::report_control_(bool old_power, uint8_t old_mode, uint16_t old_target, bool had_status) {
  // A matching reply is ours; allow two seconds for an older in-flight status.
  auto external = [](auto &pending, uint32_t sent, uint16_t value, uint16_t old) {
    if (pending >= 0) {
      if (value == pending) { pending = -1; return false; }
      if (millis() - sent < 2000) return false;
      pending = -1;
      return true;
    }
    return value != old;
  };
  const bool power = external(pending_power_, power_sent_, status_[0], old_power);
  const bool mode = external(pending_mode_, mode_sent_, status_[1], old_mode);
  const bool target = external(pending_target_, target_sent_, be16(status_.data() + model_->target), old_target);
  if (power && !status_[0]) {
    // The MCU already stopped; an echoed OFF would restart its cooldown.
    release_control_();
    stop_requested_ = true;
  }
  if (climate_ && had_status) climate_->feedback(power, mode, target);
}
void GoveeHeater::report_timer_(uint16_t word) {
  if ((word & model_->timer_mask) > 1440) return;
  status_[model_->timer] = word >> 8; status_[model_->timer + 1] = word;
  const auto minutes = timer_minutes(word, *model_);
  if (shutdown_timer_) shutdown_timer_->publish_state(minutes);
}
void GoveeHeater::sync_network_status_() {
  if (!network_status_ || !(have_status_)) return;
  const uint8_t display = status_[model_->display_flags];
  const bool reported = display & (1U << model_->display_bit);
  const bool panel_visible = model_->model == Model::H7134
                             ? reported : (status_[0] && (reported || !(display & 0x20)));
  bool visible = panel_visible;
#ifdef USE_WIFI
  if (wifi::global_wifi_component && wifi::global_wifi_component->is_disabled()) visible = false;
#endif
  const uint8_t mode = visible ? (network_status_->state ? 2 : 1) : 0;
  if (mode != network_status_sent_ && queue_.push(0xF3, &mode, 1)) {
    network_status_sent_ = mode;
  }
}
void GoveeHeater::loop() {
  const uint32_t now = millis();
  // UART0 can defer the last RX byte until the next one-second heartbeat.
  const uint32_t idle = now - last_byte_;
  // shortcut: retain delayed RX tails for 10s until LibreTiny issue #419 is fixed.
  if (idle > 10000) parser_.reset();
  uint8_t byte;
  for (size_t n = 0; n < 256 && this->available(); n++) {
    if (!this->read_byte(&byte)) break;
    last_byte_ = millis();
    parser_.feed(byte, [this](uint8_t cmd, const uint8_t *data, size_t size) { handle_(cmd, data, size); });
  }
  // RX processing can advance last_status_ beyond the loop-start timestamp.
  if (!status_timed_out_ && millis() - last_status_ >= 15000) {
    status_timed_out_ = true;
    have_status_ = false;
    if (panel_temperature_sent_ != 0) panel_temperature_sent_ = -1;
    if (climate_) climate_->cancel_restore();
    stop();
    if (temperature_) temperature_->publish_state(NAN);
    publish_control_temperature_();
    if (cutoff_remaining_) cutoff_remaining_->publish_state(NAN);
    publish_fault_();
    ESP_LOGW(TAG, "MCU status timed out after %u ms; requesting power off", unsigned(millis() - last_status_));
  }
  const uint32_t tx_now = millis();
  if (std::isfinite(auto_reflect_temperature_) && tx_now - auto_reflect_updated_ >= 300000)
    clear_auto_reflect_temperature();
  // Queue panel mirroring only when it can go out, after pending control writes.
  if (have_status_ && panel_temperature_ != panel_temperature_sent_ && queue_.empty() && queue_.can_send(tx_now)) {
    const uint8_t data[] = {uint8_t(panel_temperature_ != 0), uint8_t(panel_temperature_ >> 8),
                            uint8_t(panel_temperature_)};
    send_(0x17, data, sizeof(data));
  }
  sync_network_status_();
  if (const auto *frame = queue_.ready(tx_now)) {
    // Recheck at transmission: a queued start must not survive stale/faulted feedback.
    if ((frame->data[2] == 0x02 || (frame->data[2] == 0x01 && frame->data[5]) ||
         (frame->data[2] == 0x09 && frame->data[5])) && !allowed_()) {
      stop(); return;
    }
    ESP_LOGV(TAG, "TX %s", format_hex_pretty(frame->data.data(), frame->size).c_str());
    this->write_array(frame->data.data(), frame->size);
    if (frame->data[2] == 0x01) { pending_power_ = frame->data[5]; power_sent_ = millis(); }
    if (frame->data[2] == 0x02) { pending_mode_ = frame->data[5]; mode_sent_ = millis(); }
    if (frame->data[2] == 0x15) { pending_target_ = be16(frame->data.data() + 5); target_sent_ = millis(); }
    if (frame->data[2] == 0x17) panel_temperature_sent_ = be16(frame->data.data() + 6);
    queue_.sent(millis());
  }
}
void GoveeHeater::handle_(uint8_t command, const uint8_t *data, size_t size) {
  if (command == 0xF0 && size == 1) return;
  ESP_LOGD(TAG, "RX cmd=%02X len=%u data=%s", command, unsigned(size), format_hex_pretty(data, size).c_str());
  if (command == 0xF7 && size == 4) {
    if (mcu_firmware_version_) mcu_firmware_version_->publish_state(mcu_version_text(data, size));
  } else if (command == 0xF2) {
    if (!valid_status(data, size, *model_)) { ESP_LOGW(TAG, "Invalid full status"); return; }
    const bool old_power = status_[0], had_status = have_status_;
    const uint8_t old_mode = status_[1];
    const uint16_t old_target = be16(status_.data() + model_->target);
    if (have_status_ && data[0] && !status_[0]) stop_requested_ = false;
    std::copy(data, data + size, status_.begin());
    if (!have_status_ || millis() - last_status_ >= 15000) network_status_sent_ = 0xFF;
    have_status_ = true; status_timed_out_ = false; last_status_ = millis();
    // The stock MCU uses status byte 4 as a momentary night-light toggle event.
    if (model_->model == Model::H7131) {
      if (data[4] != 0 && light_button_) light_button_->trigger("toggle");
      status_[4] = 0;
    }
    if (!allowed_()) stop();
    // Hand off before temperature callbacks can issue another thermostat command.
    report_control_(old_power, old_mode, old_target, had_status);
    if (temperature_) temperature_->publish_state(valid_temperature(be16(data + model_->temperature)) ? celsius(be16(data + model_->temperature)) : NAN);
    publish_control_temperature_();
    if (appliance_running_) appliance_running_->publish_state(data[0]);
    if (display_report_) display_report_->publish_state(data[model_->display_flags] & (1 << model_->display_bit));
    if (warnings_raw_) warnings_raw_->publish_state(data[model_->warnings]);
    if (panel_interaction_ && model_->model == Model::H7131 && (data[model_->warnings] & 0x80))
      panel_interaction_->trigger("interaction");
    if (overheat_) overheat_->publish_state(data[model_->warnings] & 1);
    if (auto_shutdown_) auto_shutdown_->publish_state(data[model_->warnings] & WARNING_AUTO_SHUTDOWN);
    if (tip_over_) tip_over_->publish_state(data[model_->warnings] & 4);
    if (sensor_fault_) sensor_fault_->publish_state(data[model_->warnings] & 8);
    report_timer_(be16(data + model_->timer));
    if (cutoff_remaining_) cutoff_remaining_->publish_state(be16(data + model_->runtime));
    publish_fault_();
    if (climate_) climate_->restore_on_boot();
    if (switches_[5]) switches_[5]->report_state(data[model_->flags] & (1 << model_->lock_bit));
    if (switches_[7]) switches_[7]->report_state(model_->model == Model::H7134
        ? !(data[model_->display_flags] & 0x80)
        : (data[model_->display_flags] & 0x20));
  } else if (model_->model == Model::H7134 && command == 0x08 && size == 1 &&
             (data[0] == 0 || data[0] == 0x80 || data[0] == 3)) {
    if (light_button_) light_button_->trigger(data[0] == 3 ? "toggle" : (data[0] == 0x80 ? "turn_on" : "turn_off"));
  } else if (command == 0x03 && size == 1 && data[0] <= 1) {
    status_[model_->flags] = (status_[model_->flags] & ~(1 << model_->swing_bit)) | (data[0] << model_->swing_bit);
    if (climate_) {
      climate_->swing_mode = data[0] ? climate::CLIMATE_SWING_HORIZONTAL : climate::CLIMATE_SWING_OFF;
      climate_->publish_state();
    }
  } else if (command == 0x04 && size == 2) {
    report_timer_(be16(data));
  } else if (command == 0x16 && size == 2) {
    // Full status must keep arriving; a lone temperature reply cannot refresh the fault state.
    status_[model_->temperature] = data[0]; status_[model_->temperature + 1] = data[1];
    if (!valid_temperature(be16(data))) stop();
    if (temperature_) temperature_->publish_state(have_status_ && millis() - last_status_ < 15000 && valid_temperature(be16(data)) ? celsius(be16(data)) : NAN);
    publish_control_temperature_();
    publish_fault_();
  } else if (command == 0x01 && size == 1 && data[0] <= 1) {
    const bool old_power = status_[0];
    if (have_status_ && data[0] && !status_[0]) stop_requested_ = false;
    status_[0] = data[0];
    report_control_(old_power, status_[1], be16(status_.data() + model_->target), have_status_);
    if (appliance_running_) appliance_running_->publish_state(data[0]);
    send_(0xF1);
  } else if (command == 0x02 && size == 1 && data[0] <= 5) {
    const uint8_t old_mode = status_[1];
    status_[1] = data[0];
    report_control_(status_[0], old_mode, be16(status_.data() + model_->target), have_status_);
    send_(0xF1);
  } else if (command == 0x15 && size == 2 && valid_target(be16(data), *model_)) {
    const uint16_t old_target = be16(status_.data() + model_->target);
    status_[model_->target] = data[0]; status_[model_->target + 1] = data[1];
    report_control_(status_[0], status_[1], old_target, have_status_);
  } else if (command == 0x09 && size == 1 && data[0] <= 4) {
    status_[2] = data[0];
  }
}
void HeaterSwitch::report_state(bool state) {
  if (boot_state_) {
    const bool desired = *boot_state_;
    boot_state_.reset();
    if (desired != state) { write_state(desired); return; }
  }
  publish_state(state);
}
void HeaterSwitch::write_state(bool state) { parent_->control_switch(command_, state); }
void ShutdownTimer::control(float minutes) {
  if (std::isfinite(minutes) && minutes >= 0 && minutes <= 1440 && minutes == std::floor(minutes))
    parent_->set_timer(static_cast<uint16_t>(minutes));
}
} }
