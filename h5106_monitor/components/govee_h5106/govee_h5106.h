#pragma once
#include "protocol.h"
#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/number/number.h"
#include "esphome/components/datetime/time_entity.h"
#include <deque>

namespace esphome { namespace govee_h5106 {
class GoveeH5106;
class ProfileSwitch : public switch_::Switch {
 public:
  ProfileSwitch(GoveeH5106 *parent, uint8_t index) : parent_(parent), index_(index) {}
 protected:
  void write_state(bool value) override;
  GoveeH5106 *parent_;
  uint8_t index_;
};
class ProfileBrightness : public number::Number {
 public:
  ProfileBrightness(GoveeH5106 *parent, uint8_t index) : parent_(parent), index_(index) {}
 protected:
  void control(float value) override;
  GoveeH5106 *parent_;
  uint8_t index_;
};
class ProfileTime : public datetime::TimeEntity {
 public:
  ProfileTime(GoveeH5106 *parent, uint8_t index) : parent_(parent), index_(index) {}
  void publish_time(uint8_t hour, uint8_t minute) { hour_ = hour; minute_ = minute; second_ = 0; publish_state(); }
 protected:
  void control(const datetime::TimeCall &call) override;
  GoveeH5106 *parent_;
  uint8_t index_;
};
class GoveeH5106 : public PollingComponent, public uart::UARTDevice {
 public:
  void set_status_id(binary_sensor::BinarySensor *status) { network_status_ = status; }
  void set_wifi_icon(uint8_t mode);
  void set_display_setting(uint8_t command, uint8_t value);
  void setup() override;
  void loop() override;
  void update() override;
  void dump_config() override;
  void set_temperature(sensor::Sensor *value) { temperature_ = value; }
  void set_humidity(sensor::Sensor *value) { humidity_ = value; }
  void set_pm25(sensor::Sensor *value) { pm25_ = value; }
  void set_connected(binary_sensor::BinarySensor *value) { connected_ = value; }
  void set_time_id(time::RealTimeClock *clock) { clock_ = clock; }
  void set_profile_switch(size_t index, ProfileSwitch *value) { profile_switches_[index] = value; }
  void set_profile_brightness(size_t index, ProfileBrightness *value) { profile_brightness_[index] = value; }
  void set_profile_time(size_t index, ProfileTime *value) { profile_times_[index] = value; }
  uint8_t profile_value(size_t index) const { return (pending_mask_ & (1U << index)) ? pending_[index] : (profile_inflight_ ? sent_profile_[index] : profile_[index]); }
  bool change_profile(size_t index, const uint8_t *data, size_t size);
  bool send(uint8_t command, const uint8_t *data = nullptr, size_t size = 0);
 protected:
  void sync_network_status_();
  binary_sensor::BinarySensor *network_status_{nullptr};
  uint8_t network_status_sent_{0xFF};
  bool icon_requested_{false};
  void handle_(uint8_t command, const uint8_t *data, size_t size);
  void readings_(const uint8_t *data, size_t size);
  void expire_();
  void profiles_(const uint8_t *data, size_t size);
  void send_profiles_();
  void sync_clock_();
  enum class ClockSync : uint8_t { NONE, CALENDAR, FULL };
  time::RealTimeClock *clock_{nullptr};
  ClockSync clock_sync_{ClockSync::NONE};
  void publish_profiles_();
  std::array<uint8_t, 12> profile_{}, pending_{}, sent_profile_{};
  std::array<ProfileSwitch *, 2> profile_switches_{};
  std::array<ProfileBrightness *, 2> profile_brightness_{};
  std::array<ProfileTime *, 4> profile_times_{};
  uint16_t pending_mask_{0};
  uint32_t last_profile_{0}, profile_sent_at_{0};
  bool have_profile_{false}, profile_inflight_{false};
  Parser parser_;
  struct Frame { std::array<uint8_t, 28> data{}; size_t size{0}; };
  std::deque<Frame> queue_;
  sensor::Sensor *temperature_{nullptr}, *humidity_{nullptr}, *pm25_{nullptr};
  binary_sensor::BinarySensor *connected_{nullptr};
  uint32_t last_byte_{0}, last_status_{0}, last_tx_{0};
  bool have_identity_{false}, have_status_{false};
};
} }
