#pragma once
#include "esphome/components/event/event.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/number/number.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "protocol.h"
#include <functional>

namespace esphome { namespace govee_h7123 {
class GoveeH7123;
class WearCoefficient : public number::Number {
 public:
  WearCoefficient(GoveeH7123 *parent, uint8_t selector) : parent_(parent), selector_(selector) {}
 protected:
  void control(float value) override;
  GoveeH7123 *parent_;
  uint8_t selector_;
};
class ShutdownTimer : public number::Number {
 public:
  explicit ShutdownTimer(GoveeH7123 *parent) : parent_(parent) {}
 protected:
  void control(float minutes) override;
  GoveeH7123 *parent_;
};
class PurifierFan : public fan::Fan {
 public:
  explicit PurifierFan(GoveeH7123 *parent) : parent_(parent) {}
  fan::FanTraits get_traits() override {
    fan::FanTraits traits(false, true, false, 15);
    this->wire_preset_modes_(traits);
    return traits;
  }
  void setup_restore() { boot_state_ = this->restore_state_(); }
  void restore_on_boot();
  bool restore_pending() const { return boot_state_.has_value(); }
  void report_mode(uint8_t mode, uint8_t custom_speed);
 protected:
  void control(const fan::FanCall &call) override;
  GoveeH7123 *parent_;
  optional<fan::FanRestoreState> boot_state_;
};
class PurifierSwitch : public switch_::Switch {
 public:
  PurifierSwitch(GoveeH7123 *parent, uint8_t command) : parent_(parent), command_(command) {}
  void setup_restore() { boot_state_ = get_initial_state_with_restore_mode(); }
  void report_state(bool state);
  void restore_on_boot();
 protected:
  void write_state(bool state) override;
  GoveeH7123 *parent_;
  uint8_t command_;
  optional<bool> boot_state_, reported_state_;
};
class GoveeH7123 : public PollingComponent, public uart::UARTDevice {
 public:
  void set_status_id(binary_sensor::BinarySensor *status) { network_status_ = status; }
  void set_wifi_icon(uint8_t mode);
  void reset_filter_life();
  void set_mcu_firmware_version(text_sensor::TextSensor *value) { mcu_firmware_version_ = value; }
  void set_mcu_hardware_version(text_sensor::TextSensor *value) { mcu_hardware_version_ = value; }
  void setup() override;
  void update() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  bool can_send(size_t count) const { return tx_queue_.free_slots() >= count; }
  void send(uint8_t command, const uint8_t *payload = nullptr, size_t size = 0);
  void send_value(uint8_t command, uint8_t value) { send(command, &value, 1); }
  void set_timer(uint16_t minutes);
  void set_wear_coefficient(uint8_t selector, number::Number *value) {
    if (selector >= 1 && selector <= 6) wear_coefficients_[selector - 1] = value;
  }
  void set_connected(binary_sensor::BinarySensor *value) { connected_ = value; }
  void set_fan(PurifierFan *value) { fan_ = value; }
  void set_auto_mode_output(std::function<int(uint8_t)> callback) { auto_mode_output_ = callback; }
  void set_child_lock(PurifierSwitch *value) { child_lock_ = value; }
  void set_display_sleep(PurifierSwitch *value) { display_sleep_ = value; }
  void set_air_quality(text_sensor::TextSensor *value) { air_quality_ = value; }
  void set_pm25(sensor::Sensor *value) { pm25_ = value; }
  void set_filter_life(sensor::Sensor *value) { filter_life_ = value; }
  void set_filter_use_counter(sensor::Sensor *value) { filter_use_counter_ = value; }
  void set_display_temporarily_awake(binary_sensor::BinarySensor *value) { display_temporarily_awake_ = value; }
  void set_panel_interaction(event::Event *value) { panel_interaction_ = value; }
  void set_filter_expired(binary_sensor::BinarySensor *value) { filter_expired_ = value; }
  void set_filter_warning(binary_sensor::BinarySensor *value) { filter_warning_ = value; }
  void set_shutdown_timer(ShutdownTimer *value) { shutdown_timer_ = value; }
 protected:
  void sync_network_status_();
  binary_sensor::BinarySensor *network_status_{nullptr};
  uint8_t network_status_sent_{0xFF};

  void handle_(uint8_t command, const uint8_t *data, size_t size);
  void report_timer_(uint8_t high, uint8_t low);
  void update_auto_();

  text_sensor::TextSensor *mcu_firmware_version_{nullptr};
  text_sensor::TextSensor *mcu_hardware_version_{nullptr};
  std::array<number::Number *, 6> wear_coefficients_{};
  Parser parser_;
  TxQueue tx_queue_;
  PurifierFan *fan_{nullptr};
  PurifierSwitch *child_lock_{nullptr};
  PurifierSwitch *display_sleep_{nullptr};
  text_sensor::TextSensor *air_quality_{nullptr};
  sensor::Sensor *pm25_{nullptr};
  sensor::Sensor *filter_life_{nullptr};
  sensor::Sensor *filter_use_counter_{nullptr};
  binary_sensor::BinarySensor *display_temporarily_awake_{nullptr};
  event::Event *panel_interaction_{nullptr};
  binary_sensor::BinarySensor *filter_expired_{nullptr};
  binary_sensor::BinarySensor *filter_warning_{nullptr};
  ShutdownTimer *shutdown_timer_{nullptr};
  std::array<uint8_t, 12> status_{};
  binary_sensor::BinarySensor *connected_{nullptr};
  bool have_status_{false}, mcu_connected_{false};
  uint8_t auto_output_{0xFF};
  std::function<int(uint8_t)> auto_mode_output_;
  uint32_t last_byte_{0}, last_status_{0};
};
} }
