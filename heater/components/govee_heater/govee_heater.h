#pragma once
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/number/number.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/event/event.h"
#include "protocol.h"
#include <functional>
#include <cmath>
#include "esphome/core/preferences.h"

namespace esphome { namespace govee_heater {
class GoveeHeater;
class HeaterClimate : public climate::Climate {
 public:
  explicit HeaterClimate(GoveeHeater *parent);
  void set_thermostat(climate::Climate *value);
  void setup_restore();
  void restore_on_boot();
  bool restore_pending() const { return boot_state_.has_value(); }
  void cancel_restore() { boot_state_.reset(); }
  void feedback(bool external_power, bool external_mode, bool external_target = false);
  void apply_thermostat();
  uint8_t auto_heat_level() const { return auto_heat_level_; }
  void set_auto_mode_output(std::function<int(bool, float, float)> callback) { auto_mode_output_ = callback; }
 protected:
  friend class GoveeHeater;
  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;
  void sync_();
  GoveeHeater *parent_;
  climate::Climate *thermostat_{nullptr};
  optional<climate::ClimateDeviceRestoreState> boot_state_;
  std::function<int(bool, float, float)> auto_mode_output_;
  uint8_t auto_heat_level_{0};
  uint32_t auto_heat_changed_at_{0};
  void reset_auto_output_() {
    auto_heat_level_ = 0;
    if (auto_mode_output_) auto_mode_output_(false, NAN, NAN);
  }
};
class HeaterSwitch : public switch_::Switch {
 public:
  HeaterSwitch(GoveeHeater *parent, uint8_t command) : parent_(parent), command_(command) {}
  void setup_restore() { boot_state_ = get_initial_state_with_restore_mode(); }
  void report_state(bool state);
 protected:
  void write_state(bool state) override;
  GoveeHeater *parent_;
  uint8_t command_;
  optional<bool> boot_state_;
};
class ShutdownTimer : public number::Number {
 public:
  explicit ShutdownTimer(GoveeHeater *parent) : parent_(parent) {}
 protected:
  void control(float minutes) override;
  GoveeHeater *parent_;
};
class GoveeHeater : public PollingComponent, public uart::UARTDevice {
 public:
  void set_status_id(binary_sensor::BinarySensor *status) { network_status_ = status; }
  void set_wifi_icon(uint8_t mode);
  void set_auto_reflect_temperature(float temperature_c);
  void clear_auto_reflect_temperature();
  void set_model(Model value) { model_ = &model_config(value); queue_.set_interval(model_->packet_interval); }
  void set_mcu_firmware_version(text_sensor::TextSensor *value) { mcu_firmware_version_ = value; }
  void setup() override;
  void update() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::DATA + 1; }
  float control_temperature() const {
    if (std::isfinite(auto_reflect_temperature_)) return auto_reflect_temperature_;
    const auto raw = be16(status_.data() + model_->temperature);
    return have_status_ && valid_temperature(raw) ? celsius(raw) : NAN;
  }
  bool stop_requested() const { return stop_requested_; }
  void start_heating();
  void start_fan();
  void thermostat_heat();
  void thermostat_fan();
  void thermostat_stop();
  void set_climate(HeaterClimate *value) { climate_ = value; }
  void set_light_button(event::Event *value) { light_button_ = value; }
  void stop();
  void set_level(uint8_t level);
  void set_timer(uint16_t minutes);
  void control_switch(uint8_t command, bool state);
  void set_switch(uint8_t command, HeaterSwitch *value) { switches_[command] = value; }
  void set_display_visible(binary_sensor::BinarySensor *value) { display_report_ = value; }
  void set_display_temporarily_awake(binary_sensor::BinarySensor *value) { display_report_ = value; }
  void set_shutdown_timer(ShutdownTimer *value) { shutdown_timer_ = value; }
#define SENSOR_SETTER(name) void set_##name(sensor::Sensor *value) { name##_ = value; }
  SENSOR_SETTER(temperature)
  SENSOR_SETTER(control_temperature)
  SENSOR_SETTER(cutoff_remaining)
  SENSOR_SETTER(warnings_raw)
#undef SENSOR_SETTER
#define BINARY_SETTER(name) void set_##name(binary_sensor::BinarySensor *value) { name##_ = value; }
  void set_panel_interaction(event::Event *value) { panel_interaction_ = value; }
  BINARY_SETTER(auto_reflect_active)
  BINARY_SETTER(appliance_running)
  BINARY_SETTER(fault)
  BINARY_SETTER(connected)
  BINARY_SETTER(overheat)
  BINARY_SETTER(tip_over)
  BINARY_SETTER(sensor_fault)
  BINARY_SETTER(auto_shutdown)
#undef BINARY_SETTER
 protected:
  void sync_network_status_();
  binary_sensor::BinarySensor *network_status_{nullptr};
  uint8_t network_status_sent_{0xFF};

  friend class HeaterClimate;
  void report_control_(bool old_power, uint8_t old_mode, uint16_t old_target, bool had_status);
  void release_control_();
  void auto_control_(uint16_t target, uint8_t output);
  bool send_(uint8_t command, const uint8_t *data = nullptr, size_t size = 0);
  bool value_(uint8_t command, uint8_t value) { return send_(command, &value, 1); }
  void handle_(uint8_t command, const uint8_t *data, size_t size);
  void report_timer_(uint16_t word);
  void publish_fault_();
  void publish_control_temperature_();
  bool allowed_() const;
  void start_(uint8_t mode);

  text_sensor::TextSensor *mcu_firmware_version_{nullptr};
  const ModelConfig *model_{&model_config(Model::H7131)};
  Parser parser_;
  TxQueue queue_;
  std::array<uint8_t, 15> status_{};
  std::array<HeaterSwitch *, 8> switches_{};
  HeaterClimate *climate_{nullptr};
  event::Event *light_button_{nullptr};
  ShutdownTimer *shutdown_timer_{nullptr};
  float auto_reflect_temperature_{NAN};
  uint32_t auto_reflect_updated_{0};
  sensor::Sensor *control_temperature_{nullptr};
  sensor::Sensor *temperature_{nullptr}, *cutoff_remaining_{nullptr}, *warnings_raw_{nullptr};
  event::Event *panel_interaction_{nullptr};
  binary_sensor::BinarySensor *auto_reflect_active_{nullptr};
  binary_sensor::BinarySensor *display_report_{nullptr}, *appliance_running_{nullptr}, *fault_{nullptr}, *connected_{nullptr}, *overheat_{nullptr}, *tip_over_{nullptr}, *sensor_fault_{nullptr}, *auto_shutdown_{nullptr};
  uint32_t last_byte_{0}, last_status_{0};
  uint8_t level_{1}, heartbeat_{0};
  bool have_status_{false}, status_timed_out_{false}, stop_requested_{false};
  int8_t pending_power_{-1}, pending_mode_{-1};
  int32_t pending_target_{-1};
  uint32_t power_sent_{0}, mode_sent_{0}, target_sent_{0};
  int8_t run_mode_{-1}, auto_output_{-1};
  uint16_t auto_target_{0};
  uint16_t panel_temperature_{0};
  int32_t panel_temperature_sent_{0};
};
} }
