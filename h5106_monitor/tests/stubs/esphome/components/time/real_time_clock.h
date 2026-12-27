#pragma once
#include "esphome_test.h"
#include <ctime>
#include <cstdlib>
namespace esphome {
// Model ESPHome's configured timezone independently of the host libc timezone.
struct TestConfiguredTimezone {
  std::string previous;
  bool had_previous;
  TestConfiguredTimezone() : had_previous(getenv("TZ") != nullptr) {
    if (had_previous) previous=getenv("TZ");
    setenv("TZ", "America/Chicago", 1);tzset();
  }
  ~TestConfiguredTimezone() {
    if (had_previous) setenv("TZ", previous.c_str(), 1); else unsetenv("TZ");
    tzset();
  }
};
struct ESPTime {
  uint8_t second=39, minute=46, hour=12, day_of_week=6, day_of_month=30, month=0;
  uint16_t year=2026;
  uint32_t timestamp=1793382399;
  uint16_t day_of_year=303;
  bool is_valid() const {
    return year>=2019 && month>=1 && month<=12 && day_of_month>=1 && day_of_month<=31 &&
           day_of_week>=1 && day_of_week<=7 && day_of_year>=1 && day_of_year<=366 &&
           hour<24 && minute<60 && second<=60;
  }
  static ESPTime from_epoch_local(time_t epoch) {
    TestConfiguredTimezone timezone;
    const auto *t=localtime(&epoch); ESPTime result;
    result.year=t->tm_year+1900;result.month=t->tm_mon+1;result.day_of_month=t->tm_mday;
    result.hour=t->tm_hour;result.minute=t->tm_min;result.second=t->tm_sec;
    result.day_of_week=t->tm_wday+1;result.day_of_year=t->tm_yday+1;result.timestamp=epoch;
    return result;
  }
  void recalc_timestamp_local() {
    TestConfiguredTimezone timezone;
    std::tm t{};
    t.tm_year=year-1900;t.tm_mon=month-1;t.tm_mday=day_of_month;
    t.tm_hour=hour;t.tm_min=minute;t.tm_sec=second;t.tm_isdst=-1;
    timestamp=mktime(&t);
  }
  void recalc_timestamp_utc(bool) {
    std::tm t{};
    t.tm_year=year-1900; t.tm_mon=month-1; t.tm_mday=day_of_month;
    t.tm_hour=hour; t.tm_min=minute; t.tm_sec=second;
    timestamp=timegm(&t);
  }
  static int32_t timezone_offset() { return -18000; }
};
namespace time { class RealTimeClock {
 public:
  ESPTime value;
  std::function<void()> callback;
  ESPTime now() { return value; }
  template<class F> void add_on_time_sync_callback(F f) { callback=f; }
}; }
}
