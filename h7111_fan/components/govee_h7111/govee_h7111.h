#pragma once
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/core/automation.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/number/number.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/event/event.h"
#include "protocol.h"
#include <cmath>
#include <functional>
namespace esphome { namespace govee_h7111 {
class GoveeH7111;
class TowerFan : public fan::Fan {
 public:
  explicit TowerFan(GoveeH7111 *parent): parent_(parent) {}
  fan::FanTraits get_traits() override {
    fan::FanTraits traits(true, true, false, 8);
    wire_preset_modes_(traits); return traits;
  }
  void setup_restore() { boot_state_ = restore_state_(); }
  bool restore_pending() const { return boot_state_.has_value(); }
  void restore_on_boot();
  void report(bool power, uint8_t mode, uint8_t speed, bool oscillation);
  const std::string &selected_preset() const { return preset_; }
 protected:
  void control(const fan::FanCall &call) override;
  GoveeH7111 *parent_;
  optional<fan::FanRestoreState> boot_state_;
  std::string preset_;
};
class DisplaySleep : public switch_::Switch {
 public:
  explicit DisplaySleep(GoveeH7111 *parent): parent_(parent) {}
  void setup_restore() { boot_state_ = get_initial_state_with_restore_mode(); }
  void report(bool value);
  void restore_on_boot();
 protected:
  void write_state(bool value) override;
  GoveeH7111 *parent_;
  optional<bool> boot_state_, reported_;
};
class ShutdownTimer : public number::Number {
 public:
  explicit ShutdownTimer(GoveeH7111 *parent): parent_(parent) {}
 protected:
  void control(float value) override;
  GoveeH7111 *parent_;
};
class AutoTemperature : public number::Number {
 public:
  AutoTemperature(GoveeH7111 *parent, bool full_speed) : parent_(parent), full_speed_(full_speed) {}
  float load(float fallback);
 protected:
  void control(float value) override;
  GoveeH7111 *parent_;
  bool full_speed_;
  ESPPreferenceObject preference_;
};
class GoveeH7111 : public PollingComponent, public uart::UARTDevice {
 public:
  void set_status_id(binary_sensor::BinarySensor *status) { network_status_ = status; }
  void setup() override;
  void update() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  bool can_send(size_t count) const { return tx_.free_slots() >= count; }
  bool send(uint8_t command, const uint8_t *data=nullptr, size_t size=0);
  bool send_value(uint8_t command, uint8_t value) { return send(command,&value,1); }
  void query();
  void set_wifi_icon(uint8_t mode);
  void set_test_mode(uint8_t value) { send_value(0xF5,value); }
  void set_output(uint8_t mode, uint8_t speed);
  void control_fan(const fan::FanCall &call);
  bool set_display_sleep(bool value);
  void set_timer(uint16_t minutes);
  void set_custom_output(std::function<int(uint32_t)> callback) { custom_output_=callback; }
  void set_auto_reflect_temperature(float temperature_c);
  void set_auto_reflect_active(binary_sensor::BinarySensor *value) { auto_reflect_active_ = value; }
  void set_auto_temperature_number(AutoTemperature *value, bool full_speed) {
    auto_temperatures_[full_speed] = value;
  }
  bool set_auto_threshold(float temperature_c, bool full_speed);
  void set_fan(TowerFan *v) { fan_=v; }
  void set_display_sleep(DisplaySleep *v) { display_sleep_=v; }
  void set_shutdown_timer(ShutdownTimer *v) { timer_=v; }
  void set_connected(binary_sensor::BinarySensor *v) { connected_=v; }
  void set_motor_running(binary_sensor::BinarySensor *v) { motor_running_=v; }
  void set_display_visible(binary_sensor::BinarySensor *v) { display_visible_=v; }
  void set_mcu_firmware_version(text_sensor::TextSensor *v) { firmware_=v; }
  void set_mcu_hardware_version(text_sensor::TextSensor *v) { hardware_=v; }
  void set_controller_event(event::Event *v) { controller_event_=v; }
 protected:
  void sync_network_status_();
  binary_sensor::BinarySensor *network_status_{nullptr};
  uint8_t network_status_sent_{0xFF};
  friend class TowerFan;
  void handle_(uint8_t command,const uint8_t *data,size_t size);
  void publish_fan_();
  void apply_auto_output_();
  void clear_auto_reflect_temperature_();
  void publish_auto_thresholds_();
  void command_pending_(int power, int mode, int speed, int oscillation) {
    target_power_=power; target_mode_=mode; target_speed_=speed; target_oscillation_=oscillation;
    retries_=0; pending_=true; pending_since_=millis();
  }
  bool retry_pending_();
  Parser parser_;
  TxQueue tx_;
  TowerFan *fan_{nullptr}; DisplaySleep *display_sleep_{nullptr}; ShutdownTimer *timer_{nullptr};
  binary_sensor::BinarySensor *connected_{nullptr}, *motor_running_{nullptr}, *display_visible_{nullptr};
  text_sensor::TextSensor *firmware_{nullptr}, *hardware_{nullptr};
  event::Event *controller_event_{nullptr};
  std::array<uint8_t,8> status_{};
  bool have_status_{false}, linked_{false}, pending_{false}, custom_active_{false}, retain_off_settings_{false};
  uint32_t last_byte_{0}, last_status_{0}, pending_since_{0}, custom_since_{0};
  uint8_t heartbeat_{0}, custom_last_{0xFF}, retries_{0};
  int target_power_{-1}, target_mode_{0}, target_speed_{0}, target_oscillation_{-1};
  std::string selected_preset_;
  std::function<int(uint32_t)> custom_output_;
  std::array<AutoTemperature *, 2> auto_temperatures_{};
  std::array<float, 2> auto_thresholds_{{22.0f, 28.0f}};
  binary_sensor::BinarySensor *auto_reflect_active_{nullptr};
  float auto_reflect_temperature_{NAN};
  uint32_t auto_reflect_updated_{0};
  int auto_speed_{0};
  bool auto_active_{false};
  int auto_last_{-1};
  uint8_t auto_wait_mode_{0};
};
template<typename... Ts> class AutoReflectAction : public Action<Ts...> {
 public:
  explicit AutoReflectAction(GoveeH7111 *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(float, temperature_c)
  void play(const Ts &... x) override { parent_->set_auto_reflect_temperature(this->temperature_c_.value(x...)); }
 protected:
  GoveeH7111 *parent_;
};
template<typename... Ts> class WifiIconAction : public Action<Ts...> {
 public:
  explicit WifiIconAction(GoveeH7111 *p): parent_(p) {}
  TEMPLATABLE_VALUE(uint8_t,mode)
  void play(const Ts &... x) override { parent_->set_wifi_icon(mode_.value(x...)); }
 protected: GoveeH7111 *parent_;
};
template<typename... Ts> class SetOutputAction : public Action<Ts...> {
 public:
  explicit SetOutputAction(GoveeH7111 *p): parent_(p) {}
  TEMPLATABLE_VALUE(uint8_t,mode)
  TEMPLATABLE_VALUE(uint8_t,speed)
  void play(const Ts &... x) override { parent_->set_output(mode_.value(x...),speed_.value(x...)); }
 protected: GoveeH7111 *parent_;
};
template<typename... Ts> class TestModeAction : public Action<Ts...> {
 public:
  explicit TestModeAction(GoveeH7111 *p): parent_(p) {}
  TEMPLATABLE_VALUE(uint8_t,value)
  void play(const Ts &... x) override { parent_->set_test_mode(value_.value(x...)); }
 protected: GoveeH7111 *parent_;
};
} }
