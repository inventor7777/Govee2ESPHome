#include "govee_h5106/govee_h5106.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h5106;
class Device : public GoveeH5106 {
 public:
  using GoveeH5106::handle_;
  size_t queued() const { return queue_.size(); }
  void clear() { queue_.clear(); tx.clear(); }
};
std::vector<uint8_t> frame(uint8_t cmd, const std::vector<uint8_t> &p) {
  std::vector<uint8_t> f={0x55,1,uint8_t(p.size()),0,0,0,cmd};
  f.insert(f.end(),p.begin(),p.end());uint8_t sum=0;for(auto v:f)sum+=v;f.push_back(sum);return f;
}
class TimeSetting : public ProfileTime {
 public:
  using ProfileTime::ProfileTime;
  using ProfileTime::control;
};
int main() {
  setenv("TZ", "America/Chicago", 1);tzset();
  // Exact captured PT payloads: all three settings use independent scalar writes.
  for (uint8_t cmd : {0x02, 0x17, 0x12}) {
    for (size_t value = 0; value < 2; value++) {
      Device device; device.set_display_setting(cmd,value);
      test_now += 200; device.loop();
      std::vector<uint8_t> payload(20,0);
      payload[0]=0x33;payload[1]=cmd;payload[2]=value;
      payload[19]=0x33 ^ cmd ^ value;
      assert(device.tx.size()==1 && device.tx[0]==frame(0x83,payload));
      device.set_display_setting(cmd,2);assert(device.queued()==0);
      device.set_display_setting(0xFF,0);assert(device.queued()==0);
    }
  }

  Device no_clock;
  no_clock.handle_(0xCA, nullptr, 0);
  test_now += 200;
  no_clock.loop();
  assert(no_clock.tx.empty());

  Device early_request;
  time::RealTimeClock early_clock;
  early_request.set_time_id(&early_clock);
  early_request.setup();
  const auto request = frame(0xCA, {});
  early_request.rx.insert(early_request.rx.end(), request.begin(), request.end());
  test_now += 200;
  early_request.loop();
  assert(early_request.tx.empty());
  early_clock.value.month = 10;
  early_clock.callback();
  test_now += 200;
  early_request.loop();
  assert(early_request.tx == std::vector<std::vector<uint8_t>>{
      frame(0xAA, {39, 46, 12, 30, 10, 0xEA, 0x07, 5})});
  test_now += 200;
  early_request.loop();
  assert(early_request.tx.size() == 1);
  Device d;sensor::Sensor temp,humidity,pm;binary_sensor::BinarySensor connected;time::RealTimeClock clock;
  d.set_temperature(&temp);d.set_humidity(&humidity);d.set_pm25(&pm);d.set_connected(&connected);
  d.set_time_id(&clock);
  d.setup();assert(!connected.state);assert(d.queued()==0);
  d.update();assert(d.queued()==2);test_now=200;d.loop();assert(d.tx.back()[6]==0x81);
  test_now+=200;d.loop();assert(d.tx.back()[6]==0x82);d.clear();
  std::vector<uint8_t> identity(44,0);d.handle_(0xC0,identity.data(),identity.size());
  assert(d.queued()==0);d.update();assert(d.queued()==1);
  test_now+=200;d.loop();assert(d.tx.back()[6]==0x82);d.clear();
  std::vector<uint8_t> p(73,0);p[0]=13;p[13]=9;p[14]=0x2e;p[22]=0x15;p[23]=0xb8;p[32]=12;
  const auto input=frame(0xC1,p);d.rx.insert(d.rx.end(),input.begin(),input.end());
  test_now=1000;d.loop();assert(connected.state);assert(std::abs(temp.state-23.5f)<0.001);
  assert(std::abs(humidity.state-55.6f)<0.001&&pm.state==12);assert(d.queued()==0); // invalid clock sends nothing
  p[0]=74;d.handle_(0xC1,p.data(),p.size());assert(temp.state==23.5f);p[0]=13;
  // Once valid, the native time source sends both clock frames.
  clock.value.month = 10;
  clock.callback();
  test_now += 200;
  d.loop();
  assert(d.tx.size()==1&&d.tx[0][6]==0xAA&&d.tx[0][7]==39&&d.tx[0][14]==5);
  test_now += 200;
  d.loop();
  assert(d.tx.size()==2&&d.tx[1][6]==0x23&&d.tx[1][11]==0xfb&&d.tx[1][12]==0);
  test_now += 200;
  d.loop();
  assert(d.tx.size()==2);

  // On a later time-source sync, the date determines the DST offset.
  d.clear();
  clock.value = ESPTime::from_epoch_local(1767333540);
  clock.callback();
  test_now += 200;
  d.loop();
  test_now += 200;
  d.loop();
  assert(d.tx[0][12]==0xEA&&d.tx[0][13]==0x07&&d.tx[0][14]==4);
  assert(d.tx[1][11]==0xFA&&d.tx[1][12]==0);

  // A malformed frame cannot refresh status; reconnect syncs the clock again.
  d.clear();
  auto bad=input;bad.back()^=1;d.rx.insert(d.rx.end(),bad.begin(),bad.end());test_now+=30001;d.loop();
  assert(!connected.state&&std::isnan(temp.state)&&std::isnan(humidity.state)&&std::isnan(pm.state));
  clock.callback();
  test_now += 200;
  d.loop();
  assert(d.tx.empty());
  d.rx.insert(d.rx.end(),input.begin(),input.end());
  test_now += 200;
  d.loop();
  assert(connected.state && d.tx.size()==1 && d.tx[0][6]==0xAA);
  test_now += 200;
  d.loop();
  assert(d.tx.size()==2 && d.tx[1][6]==0x23);

  // Keep both clock frames pending when only one queue slot is free.
  d.clear();
  for(int i=0;i<9;i++) assert(d.send(0x82));
  clock.callback();
  test_now += 200;
  d.loop();
  assert(d.queued()==8 && d.tx.size()==1 && d.tx[0][6]==0x82);
  test_now += 200;
  d.loop();
  assert(d.queued()==9);
  for(int i=0;i<9;i++) {
    test_now += 200;
    d.loop();
  }
  assert(d.tx.size()==11 && d.tx[9][6]==0xAA && d.tx[10][6]==0x23);
  d.clear();for(int i=0;i<10;i++)assert(d.send(0x82));assert(!d.send(0x82));
  assert(!d.send(0x83,nullptr,1));assert(!d.send(0x83,nullptr,21));
  // Configuration passthrough cannot zero the room readings.
  std::vector<uint8_t> config(20,0);d.handle_(0x63,config.data(),config.size());assert(temp.state==23.5f);
  config[0]=0x33;config[1]=0x19;d.handle_(0x63,config.data(),config.size());assert(temp.state==23.5f);
  // Explicit zero Celsius in the known C1 sensor slot remains a valid reading.
  p[13]=0;p[14]=0;d.handle_(0xC1,p.data(),p.size());assert(temp.state==0);
  // Captured profile spans two C1 records; do not write until complete/fresh.
  Device profile_device;
  uint8_t level=3;
  assert(!profile_device.change_profile(4,&level,1));
  std::vector<uint8_t> status(73,0);status[0]=13;
  const std::array<uint8_t,12> baseline={7,0,13,35,7,1,13,36,6,59,7,0};
  std::copy(baseline.begin(),baseline.end(),status.begin()+42);
  ProfileSwitch day(&profile_device,5),night(&profile_device,11);
  ProfileBrightness brightness(&profile_device,4);
  ProfileTime start(&profile_device,0);
  profile_device.set_profile_switch(0,&day);profile_device.set_profile_switch(1,&night);
  profile_device.set_profile_brightness(0,&brightness);profile_device.set_profile_time(0,&start);
  profile_device.handle_(0xC1,status.data(),status.size());
  assert(day.state && !night.state && brightness.state==7 && start.published && start.hour()==7);
  assert(profile_device.change_profile(4,&level,1));
  test_now+=200;profile_device.loop();
  auto expected=baseline;expected[4]=3;
  std::vector<uint8_t> payload(20,0);payload[0]=0x33;payload[1]=0x19;
  std::copy(expected.begin(),expected.end(),payload.begin()+2);
  for(size_t i=0;i<19;i++)payload[19]^=payload[i];
  assert(profile_device.tx[0]==frame(0x83,payload));
  // Another edit during the first write preserves it, even with stale poll replies.
  uint8_t enabled=1;assert(profile_device.change_profile(11,&enabled,1));
  profile_device.handle_(0xC1,status.data(),status.size());assert(brightness.state==7);
  std::copy(expected.begin(),expected.end(),status.begin()+42);
  profile_device.handle_(0xC1,status.data(),status.size());assert(brightness.state==3);
  test_now+=200;profile_device.loop();test_now+=200;profile_device.loop();
  expected[11]=1;
  std::copy(expected.begin(),expected.end(),payload.begin()+2);payload[19]=0;
  for(size_t i=0;i<19;i++)payload[19]^=payload[i];
  assert(profile_device.tx.back()==frame(0x83,payload));
  std::copy(expected.begin(),expected.end(),status.begin()+42);
  profile_device.handle_(0xC1,status.data(),status.size());assert(night.state);
  uint8_t invalid=8;assert(!profile_device.change_profile(4,&invalid,1));
  assert(!profile_device.change_profile(12,&enabled,1));
  test_now+=30000;assert(!profile_device.change_profile(4,&level,1));
  // Timeout stops the write and drops queued edits rather than retrying stale settings.
  profile_device.handle_(0xC1,status.data(),status.size());
  assert(profile_device.change_profile(4,&level,1));test_now+=200;profile_device.loop();
  assert(profile_device.change_profile(5,&enabled,1));test_now+=5000;profile_device.loop();
  assert(!profile_device.change_profile(4,&level,1));
  // Malformed profile and short C1 cannot authorize configuration writes.
  status[46]=0;profile_device.handle_(0xC1,status.data(),status.size());
  assert(!profile_device.change_profile(4,&level,1));

  Device time_device;
  std::copy(baseline.begin(),baseline.end(),status.begin()+42);
  time_device.handle_(0xC1,status.data(),status.size());
  TimeSetting time_setting(&time_device,6);
  datetime::TimeCall hour_call;hour_call.h=14;time_setting.control(hour_call);
  test_now+=200;time_device.loop();
  assert(time_device.profile_value(6)==14);
  datetime::TimeCall minute_call;minute_call.m=45;time_setting.control(minute_call);
  assert(time_device.profile_value(6)==14 && time_device.profile_value(7)==45);
  datetime::TimeCall invalid_seconds;invalid_seconds.s=1;time_setting.control(invalid_seconds);
  assert(time_device.profile_value(7)==45);

  // Stock CF BLE-configuration reports require AF01, not another status request.
  for (const auto &config : std::vector<std::vector<uint8_t>>{{1,1,0,8},{2,1,0,8,1,0},{3,1,0,8,1,0,1}}) {
    Device device;device.handle_(0xCF,config.data(),config.size());
    test_now+=200;device.loop();
    assert(device.tx.size()==1 && device.tx[0]==frame(0xAF,{1}));
  }
  Device malformed_cf;uint8_t short_cf[]={3,1,0,8,1,0};
  malformed_cf.handle_(0xCF,short_cf,sizeof(short_cf));
  malformed_cf.handle_(0xCF,short_cf,0);
  short_cf[0]=4;malformed_cf.handle_(0xCF,short_cf,sizeof(short_cf));
  assert(malformed_cf.queued()==0);

  // Live Realtek trace: checksum arrives at the start of the next 10s poll reply.
  Device delayed;binary_sensor::BinarySensor delayed_connected;
  delayed.set_connected(&delayed_connected);
  auto split=frame(0xC1,p);
  delayed.rx.insert(delayed.rx.end(),split.begin(),split.end()-1);
  test_now+=200;delayed.loop();assert(!delayed_connected.state);
  test_now+=10000;delayed.rx.push_back(split.back());
  delayed.rx.insert(delayed.rx.end(),split.begin(),split.end()-1);
  delayed.loop();assert(delayed_connected.state);
  test_now+=10000;delayed.rx.push_back(split.back());delayed.loop();assert(delayed_connected.state);
  // A genuinely abandoned partial frame expires, and a complete new frame still parses.
  delayed.rx.insert(delayed.rx.end(),split.begin(),split.begin()+15);delayed.loop();
  test_now+=30001;delayed.loop();assert(!delayed_connected.state);
  delayed.rx.insert(delayed.rx.end(),split.begin(),split.end());delayed.loop();assert(delayed_connected.state);

  // Owner's raw capture: each burst contains the previous 18-byte tail, then 63 new bytes.
  {
    const uint8_t burst[]={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x55,0x01,0x49,0x00,0x00,0x00,0xc1,0x0d,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x20,0x00,0x00,0x01,0x09,0xfb,0x07,0x28,0x17,0x16,0x00,0x00,0x01,0x1d,0x4c,0x09,0xc4,0x00,0x00,0x01,0x00,0x14,0x00,0x00,0x01,0x07,0x01,0x01,0x00,0x00,0x17,0x3b,0x07,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00};
    Device delayed_tail;sensor::Sensor reading;binary_sensor::BinarySensor link;
    delayed_tail.set_temperature(&reading);delayed_tail.set_connected(&link);
    delayed_tail.rx.insert(delayed_tail.rx.end(),std::begin(burst),std::end(burst));
    delayed_tail.loop();assert(!link.state);
    for(int poll=0;poll<4;poll++) {
      test_now+=10000;
      delayed_tail.rx.insert(delayed_tail.rx.end(),std::begin(burst),std::end(burst));
      delayed_tail.loop();assert(link.state && std::fabs(reading.state-20.8f)<0.001f);
    }
  }

  // Every split position remains valid across a polling gap, including a partial header.
  for(size_t cut=1;cut<split.size();cut++) {
    Device fragmented;binary_sensor::BinarySensor link;fragmented.set_connected(&link);
    fragmented.rx.insert(fragmented.rx.end(),split.begin(),split.begin()+cut);fragmented.loop();
    test_now+=10000;
    fragmented.rx.insert(fragmented.rx.end(),split.begin()+cut,split.end());fragmented.loop();
    assert(link.state);
  }

  // A truncated 974-byte history burst must not consume subsequent status replies.
  Device history;binary_sensor::BinarySensor history_connected;
  history.set_connected(&history_connected);
  std::vector<uint8_t> history_frame={0x55,1,0xCE,3,0,0,0xF1};
  history_frame.resize(515,0x08);
  history.rx.insert(history.rx.end(),history_frame.begin(),history_frame.end());
  test_now+=200;history.loop();history.loop();
  test_now+=1000;
  history.rx.insert(history.rx.end(),split.begin(),split.end());history.loop();
  assert(history_connected.state);
  // A header alone is not enough to resynchronize: the candidate checksum must pass.
  {
    Device damaged;binary_sensor::BinarySensor link;damaged.set_connected(&link);
    damaged.rx.insert(damaged.rx.end(),history_frame.begin(),history_frame.end());damaged.loop();damaged.loop();
    auto corrupt=split;corrupt.back()^=1;test_now+=1000;
    damaged.rx.insert(damaged.rx.end(),corrupt.begin(),corrupt.end());damaged.loop();assert(!link.state);
    test_now+=1000;damaged.rx.insert(damaged.rx.end(),split.begin(),split.end());damaged.loop();assert(link.state);
  }
  // A complete maximum-size burst is consumed over bounded loops without dropping it.
  Device large;binary_sensor::BinarySensor large_connected;large.set_connected(&large_connected);
  std::vector<uint8_t> large_frame={0x55,1,0,12,0,0,0xF1};
  large_frame.resize(3079,0);uint8_t large_sum=0;for(auto byte:large_frame)large_sum+=byte;
  large_frame.push_back(large_sum);
  large.rx.insert(large.rx.end(),large_frame.begin(),large_frame.end());
  for(int i=0;i<6;i++)large.loop();
  large.loop();
  test_now+=1000;large.rx.insert(large.rx.end(),split.begin(),split.end());large.loop();assert(large_connected.state);

  // A valid status may explicitly report unavailable sensors without losing the MCU link.
  {
    Device monitor;sensor::Sensor t,h,pm25;binary_sensor::BinarySensor link;
    monitor.set_temperature(&t);monitor.set_humidity(&h);monitor.set_pm25(&pm25);monitor.set_connected(&link);
    std::vector<uint8_t> status(73,0);status[0]=13;
    for(size_t offset:{13U,22U,31U})status[offset]=status[offset+1]=0xFF;
    monitor.handle_(0xC1,status.data(),status.size());
    assert(link.state && std::isnan(t.state) && std::isnan(h.state) && std::isnan(pm25.state));
    status[13]=8;status[14]=0x34;status[22]=0x15;status[23]=0x7c;status[31]=0;status[32]=1;
    monitor.handle_(0xC1,status.data(),status.size());
    assert(link.state && std::fabs(t.state-21.0f)<0.001f && h.state==55.0f && pm25.state==1);
  }
}
