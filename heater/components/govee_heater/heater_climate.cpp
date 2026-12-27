#include "govee_heater.h"
#include <algorithm>
#include <cmath>

namespace esphome { namespace govee_heater {
using namespace climate;
constexpr float MIN_TARGET = 5;
constexpr float MAX_TARGET = 30;
constexpr float MIN_TARGET_GAP = 1;
constexpr float DEFAULT_HEAT_TARGET = 20;
constexpr float DEFAULT_FAN_TARGET = 25;

static bool valid_range(float low, float high) {
  return low >= MIN_TARGET && high <= MAX_TARGET && high - low >= MIN_TARGET_GAP;
}
static ClimateFanMode fan_mode_for_level(uint8_t level) {
  return level == 3 ? CLIMATE_FAN_HIGH : level == 2 ? CLIMATE_FAN_MEDIUM : CLIMATE_FAN_LOW;
}
static uint8_t level_for_fan_mode(ClimateFanMode fan_mode) {
  return fan_mode == CLIMATE_FAN_HIGH ? 3 : fan_mode == CLIMATE_FAN_MEDIUM ? 2 : 1;
}
HeaterClimate::HeaterClimate(GoveeHeater *parent) : parent_(parent) {
  mode = CLIMATE_MODE_OFF;
  action = CLIMATE_ACTION_OFF;
  target_temperature_low = DEFAULT_HEAT_TARGET;
  target_temperature_high = DEFAULT_FAN_TARGET;
  fan_mode = CLIMATE_FAN_AUTO;
  swing_mode = CLIMATE_SWING_OFF;
}
ClimateTraits HeaterClimate::traits() {
  ClimateTraits result;
  result.set_feature_flags(CLIMATE_SUPPORTS_CURRENT_TEMPERATURE | CLIMATE_SUPPORTS_ACTION |
                           CLIMATE_REQUIRES_TWO_POINT_TARGET_TEMPERATURE);
  result.set_supported_modes({CLIMATE_MODE_OFF, CLIMATE_MODE_HEAT_COOL, CLIMATE_MODE_FAN_ONLY, CLIMATE_MODE_HEAT});
  result.set_supported_fan_modes({CLIMATE_FAN_AUTO, CLIMATE_FAN_LOW, CLIMATE_FAN_MEDIUM, CLIMATE_FAN_HIGH});
  result.set_supported_swing_modes({CLIMATE_SWING_OFF, CLIMATE_SWING_HORIZONTAL});
  result.set_visual_min_temperature(MIN_TARGET);
  result.set_visual_max_temperature(MAX_TARGET);
  result.set_visual_temperature_step(1.0);
  return result;
}
void HeaterClimate::setup_restore() {
  boot_state_ = this->restore_state_();
  if (boot_state_) {
    if (!valid_range(boot_state_->target_temperature_low, boot_state_->target_temperature_high)) {
      boot_state_->mode = CLIMATE_MODE_OFF;
      boot_state_->target_temperature_low = DEFAULT_HEAT_TARGET;
      boot_state_->target_temperature_high = DEFAULT_FAN_TARGET;
    }
    boot_state_->apply(this);
  }
}
void HeaterClimate::restore_on_boot() {
  if (!boot_state_) return;
  // First validated MCU status must arrive before restoring any requested output.
  auto saved = *boot_state_;
  boot_state_.reset();
  auto call = saved.to_call(this);
  // Require a new user request after a controller cutoff.
  if (parent_->status_[parent_->model_->warnings] & WARNING_AUTO_SHUTDOWN)
    call.set_mode(CLIMATE_MODE_OFF);
  call.perform();
}
void HeaterClimate::set_thermostat(Climate *value) {
  thermostat_ = value;
  thermostat_->add_on_state_callback([this](Climate &) {
    if (mode == CLIMATE_MODE_HEAT_COOL && !boot_state_) {
      apply_thermostat();
      if (thermostat_->mode == CLIMATE_MODE_OFF) mode = CLIMATE_MODE_OFF;
      sync_();
    }
  });
}
void HeaterClimate::sync_() {
  if (boot_state_) return;
  swing_mode = parent_->status_[parent_->model_->flags] & (1 << parent_->model_->swing_bit) ? CLIMATE_SWING_HORIZONTAL : CLIMATE_SWING_OFF;
  current_temperature = parent_->control_temperature();
  if (mode == CLIMATE_MODE_HEAT_COOL) {
    action = thermostat_->action == CLIMATE_ACTION_COOLING ? CLIMATE_ACTION_FAN : thermostat_->action;
  } else {
    action = mode == CLIMATE_MODE_OFF || !parent_->status_[0] || !parent_->allowed_()
                 ? CLIMATE_ACTION_OFF
                 : mode == CLIMATE_MODE_FAN_ONLY ? CLIMATE_ACTION_FAN : CLIMATE_ACTION_HEATING;
  }
  publish_state();
}
void HeaterClimate::apply_thermostat() {
  if (!thermostat_ || mode != CLIMATE_MODE_HEAT_COOL || boot_state_) return;
  if (!parent_->have_status_ && !parent_->status_timed_out_) return;
  if (!parent_->allowed_() || thermostat_->mode == CLIMATE_MODE_OFF) {
    reset_auto_output_();
    parent_->stop();
    return;
  }
  const float target = thermostat_->target_temperature_low;
  if (!valid_range(target, thermostat_->target_temperature_high)) {
    reset_auto_output_();
    parent_->stop();
    return;
  }
  const float temperature = parent_->control_temperature();
  if (!std::isfinite(temperature)) { reset_auto_output_(); parent_->stop(); return; }
  const bool heating = thermostat_->action == CLIMATE_ACTION_HEATING;
  const auto selected_fan = fan_mode.value_or(CLIMATE_FAN_AUTO);
  const bool staged_heat = heating && selected_fan == CLIMATE_FAN_AUTO;
  if (!staged_heat) auto_heat_level_ = 0;
  int level = selected_fan == CLIMATE_FAN_AUTO
                  ? (auto_mode_output_ ? auto_mode_output_(heating, target, temperature) : 0)
                  : level_for_fan_mode(selected_fan);
  if (heating && (level < 1 || level > 3)) { parent_->stop(); return; }
  const uint32_t now = millis();
  constexpr uint32_t MIN_HEAT_STAGE_MS = 30000;
  if (staged_heat && auto_heat_level_ != 0 && now - auto_heat_changed_at_ < MIN_HEAT_STAGE_MS)
    level = auto_heat_level_;
  const uint8_t output = heating ? level + parent_->model_->heat_offset
                        : thermostat_->action == CLIMATE_ACTION_COOLING ? parent_->model_->auto_fan_output : 0;
  parent_->auto_control_(target_raw(target), output);
  if (staged_heat && parent_->auto_output_ == output && level != auto_heat_level_) {
    auto_heat_level_ = level;
    auto_heat_changed_at_ = now;
  }
}
void HeaterClimate::feedback(bool external_power, bool external_mode, bool external_target) {
  if (!thermostat_ || boot_state_) return;
  if (!parent_->have_status_ && !parent_->status_timed_out_) return;
  // H7131's panel cannot set the target; its UART target is only status/acknowledgment.
  const bool panel_sets_target = parent_->model_->model == Model::H7134;
  external_target = external_target && panel_sets_target;
  if (!parent_->allowed_() || (external_power && !parent_->status_[0])) {
    parent_->stop();
    mode = CLIMATE_MODE_OFF;
    reset_auto_output_();
    auto call = thermostat_->make_call();
    call.set_mode(CLIMATE_MODE_OFF);
    call.perform();
    sync_();
    return;
  }
  const bool panel_selection = parent_->status_[0] && (external_power || external_mode);
  const bool panel_auto = parent_->status_[0] && parent_->status_[1] == parent_->model_->auto_mode &&
                          (panel_selection || external_target);
  const bool activate_auto = panel_auto && (panel_selection || mode != CLIMATE_MODE_HEAT_COOL);
  if (panel_selection && parent_->status_[1] != parent_->model_->auto_mode) {
    mode = parent_->status_[1] == parent_->model_->fan_mode ? CLIMATE_MODE_FAN_ONLY : CLIMATE_MODE_HEAT;
    reset_auto_output_();
    // Drop pending starts so they cannot undo the panel selection.
    parent_->release_control_();
    thermostat_->make_call().set_mode(CLIMATE_MODE_OFF).perform();
  }
  const uint16_t panel_target = be16(parent_->status_.data() + parent_->model_->target);
  const bool have_panel_target = panel_sets_target && valid_target(panel_target, *parent_->model_);
  if ((external_target || panel_auto) && (activate_auto || parent_->model_->model == Model::H7134 || have_panel_target)) {
    // The MCU knows only the heating target. Keep the fan target above it.
    if (have_panel_target) {
      target_temperature_low = std::min(celsius(panel_target), MAX_TARGET - MIN_TARGET_GAP);
      target_temperature_high = std::max(target_temperature_high, target_temperature_low + MIN_TARGET_GAP);
    }
    if (external_target && mode == CLIMATE_MODE_HEAT_COOL &&
        parent_->status_[0] && parent_->status_[1] == parent_->model_->auto_mode) {
      // A panel target supersedes queued HA writes; retain confirmed Auto/power.
      parent_->release_control_();
      parent_->run_mode_ = parent_->model_->auto_mode;
      parent_->auto_target_ = be16(parent_->status_.data() + parent_->model_->target);
    }
    // Use the new sample when applying a simultaneous mode/target/temperature report.
    thermostat_->current_temperature = parent_->control_temperature();
    auto call = thermostat_->make_call();
    if (activate_auto) {
      parent_->release_control_();
      mode = CLIMATE_MODE_HEAT_COOL;
      call.set_mode(CLIMATE_MODE_HEAT_COOL);
    }
    call.set_target_temperature_low(target_temperature_low).set_target_temperature_high(target_temperature_high);
    call.perform();
  }
  const uint8_t panel_level = parent_->status_[1];
  if (mode == CLIMATE_MODE_HEAT && parent_->status_[0] && panel_level >= 1 && panel_level <= 3 &&
      (panel_selection || panel_level == parent_->level_)) {
    parent_->level_ = panel_level;
    fan_mode = fan_mode_for_level(panel_level);
  }
  sync_();
}
void HeaterClimate::control(const ClimateCall &call) {
  if (!thermostat_) return;
  // A swing-only call must not restart heat or switch HVAC modes.
  const auto requested_low = call.get_target_temperature_low();
  const auto requested_high = call.get_target_temperature_high();
  if (call.get_swing_mode() && !call.get_mode() && !call.get_fan_mode() && !requested_low && !requested_high) {
    parent_->control_switch(3, *call.get_swing_mode() == CLIMATE_SWING_HORIZONTAL);
    return;
  }

  const auto requested_mode = call.get_mode().value_or(mode);
  const auto requested_fan = call.get_fan_mode();
  const bool accept_fan = requested_fan && !(requested_mode == CLIMATE_MODE_HEAT && *requested_fan == CLIMATE_FAN_AUTO);
  const bool was_regulating = mode == CLIMATE_MODE_HEAT_COOL;
  mode = parent_->allowed_() ? requested_mode : CLIMATE_MODE_OFF;
  if (accept_fan) {
    if (fan_mode != requested_fan) reset_auto_output_();
    fan_mode = *requested_fan;
  }
  if (mode == CLIMATE_MODE_HEAT && fan_mode == CLIMATE_FAN_AUTO)
    fan_mode = fan_mode_for_level(parent_->level_);

  const float low = requested_low.value_or(target_temperature_low);
  const float high = requested_high.value_or(target_temperature_high);
  if (valid_range(low, high)) {
    target_temperature_low = low;
    target_temperature_high = high;
  }
  auto engine = thermostat_->make_call();
  engine.set_target_temperature_low(target_temperature_low).set_target_temperature_high(target_temperature_high);
  if (mode == CLIMATE_MODE_HEAT_COOL) {
    if (!was_regulating) parent_->release_control_();
    engine.set_mode(CLIMATE_MODE_HEAT_COOL);
    engine.perform();
    apply_thermostat();
  } else if (call.get_mode() || requested_low || requested_high || accept_fan) {
    if (was_regulating) reset_auto_output_();
    engine.set_mode(CLIMATE_MODE_OFF);
    engine.perform();
    if (mode == CLIMATE_MODE_OFF && call.get_mode()) parent_->stop();
    if (mode == CLIMATE_MODE_FAN_ONLY && call.get_mode()) parent_->start_fan();
    if (mode == CLIMATE_MODE_HEAT && (call.get_mode() || accept_fan)) {
      parent_->set_level(level_for_fan_mode(fan_mode.value_or(CLIMATE_FAN_LOW)));
      parent_->start_heating();
    }
  }
  // Queue swing after mode changes, which clear superseded control packets.
  if (call.get_swing_mode())
    parent_->control_switch(3, *call.get_swing_mode() == CLIMATE_SWING_HORIZONTAL);
  sync_();
}
} }
