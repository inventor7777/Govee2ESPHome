#pragma once
#include "esphome/components/event/event.h"
#include "protocol.h"
#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/number/number.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome { namespace govee_h7126 {
class GoveeH7126;
class PurifierFan : public fan::Fan {
 public:
 explicit PurifierFan(GoveeH7126 *parent):parent_(parent){}
 fan::FanTraits get_traits() override {fan::FanTraits traits(false,true,false,3);wire_preset_modes_(traits);return traits;}
 void report_mode(uint8_t mode);
 void setup_restore() {boot_state_=restore_state_();}
 void restore_on_boot();
  bool restore_pending() const { return boot_state_.has_value(); }
 protected:
 void control(const fan::FanCall &call) override;
 GoveeH7126 *parent_;optional<fan::FanRestoreState> boot_state_;
};
class DisplaySleep : public switch_::Switch {
 public: explicit DisplaySleep(GoveeH7126 *parent):parent_(parent){}
 void setup_restore() {boot_state_=get_initial_state_with_restore_mode();}
 void report_state(bool state);
 void restore_on_boot();
 protected: void write_state(bool state) override;GoveeH7126 *parent_;
 optional<bool> boot_state_,reported_state_;
};
class ShutdownTimer : public number::Number {
 public: explicit ShutdownTimer(GoveeH7126 *parent):parent_(parent){}
 protected: void control(float value) override;GoveeH7126 *parent_;
};
class GoveeH7126 : public PollingComponent,public uart::UARTDevice {
 public:
  void set_status_id(binary_sensor::BinarySensor *status) { network_status_ = status; }
  void set_wifi_icon(uint8_t mode);
  void reset_filter_life();
 void setup() override;
  void update() override;
 void loop() override;
 void dump_config() override;
 float get_setup_priority() const override {return setup_priority::DATA;}
 bool can_send(size_t count) const {return queue_.free_slots()>=count;}
 bool send(uint8_t command,const uint8_t *data,size_t size);
 bool send_value(uint8_t command,uint8_t value) {return send(command,&value,1);}
 void set_fan(PurifierFan *value) {fan_=value;}
 void set_display_sleep(DisplaySleep *value) {display_sleep_=value;}
 void set_shutdown_timer(ShutdownTimer *value) {shutdown_timer_=value;}
 void set_filter_life(sensor::Sensor *value) {filter_life_=value;}
 void set_connected(binary_sensor::BinarySensor *value) {connected_=value;}
 void set_display_temporarily_awake(binary_sensor::BinarySensor *value) {display_temporarily_awake_=value;}
 void set_filter_warning(binary_sensor::BinarySensor *value) {filter_warning_=value;}
 void set_filter_expired(binary_sensor::BinarySensor *value) {filter_expired_=value;}
 void set_motor_fault(binary_sensor::BinarySensor *value) {motor_fault_=value;}
 void set_panel_interaction(event::Event *value) {panel_interaction_=value;}
 void set_mcu_firmware_version(text_sensor::TextSensor *value) {firmware_=value;}
 void set_mcu_hardware_version(text_sensor::TextSensor *value) {hardware_=value;}
 protected:
  void sync_network_status_();
  binary_sensor::BinarySensor *network_status_{nullptr};
  uint8_t network_status_sent_{0xFF};

 void handle_(uint8_t command,const uint8_t *data,size_t size);
 void report_status_();
 Parser parser_;TxQueue queue_;
 PurifierFan *fan_{nullptr};DisplaySleep *display_sleep_{nullptr};ShutdownTimer *shutdown_timer_{nullptr};
 sensor::Sensor *filter_life_{nullptr};
 binary_sensor::BinarySensor *connected_{nullptr},*display_temporarily_awake_{nullptr},*filter_warning_{nullptr},*filter_expired_{nullptr},*motor_fault_{nullptr};
 event::Event *panel_interaction_{nullptr};
 text_sensor::TextSensor *firmware_{nullptr},*hardware_{nullptr};
 std::array<uint8_t,2> status_{};
 bool have_status_{false};uint32_t last_byte_{0},last_status_{0};uint8_t heartbeat_{0};
};
} }
