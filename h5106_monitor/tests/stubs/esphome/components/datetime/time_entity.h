#pragma once
#include <optional>
#include "esphome_test.h"
namespace esphome::datetime {
class TimeCall {
 public:
  std::optional<uint8_t> h,m,s;
  std::optional<uint8_t> get_hour() const { return h; }
  std::optional<uint8_t> get_minute() const { return m; }
  std::optional<uint8_t> get_second() const { return s; }
};
class TimeEntity {
 public:
  uint8_t hour() const { return hour_; }
  uint8_t minute() const { return minute_; }
  void publish_state() { published=true; }
  bool published=false;
 protected:
  uint8_t hour_{0},minute_{0},second_{0};
  virtual void control(const TimeCall &) = 0;
};
}
