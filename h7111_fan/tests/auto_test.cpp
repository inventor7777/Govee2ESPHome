#include "../components/govee_h7111/govee_h7111.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7111;
class Hub: public GoveeH7111 {
 public:
  using GoveeH7111::handle_; using GoveeH7111::auto_active_; using GoveeH7111::pending_;
  using GoveeH7111::auto_last_; using GoveeH7111::tx_;
  void drain() { while(tx_.free_slots()<10) { test_now+=101; loop(); } }
  void status(bool power, int mode, int speed, int osc=0) {
    const uint8_t d[]={uint8_t(power),uint8_t(mode),uint8_t(speed),0,0,uint8_t(osc?0x40:0),0,0};
    handle_(0xF2,d,8);
  }
  void settle() {test_now+=1600;loop();drain();}
  void tick() {test_intervals["auto"]();drain();}
  void request_speed(int speed) {
    const float temperature = speed == 0 ? 20.0f : 22.0f + (speed - 0.75f) * 6.0f / 7.0f;
    set_auto_reflect_temperature(speed == 8 ? 28.0f : temperature);
  }
};

void test_panel_takeover_while_waiting() {
  for (bool mode_event : {false, true}) {
    Hub hub;
    TowerFan fan(&hub);
    hub.set_fan(&fan);
    fan.set_supported_preset_modes({"Nature", "Sleep", "Turbo", "Custom", "Auto"});
    hub.setup();
    hub.status(true, 1, 3);
    fan.make_call().set_preset_mode("Auto").perform();
    hub.status(true, 1, 3);
    hub.tick();
    assert(hub.auto_active_ && hub.auto_last_ == -1 && fan.preset == "Auto");
    assert(hub.tx.empty());

    const uint8_t sleep[] = {3, 4};
    if (mode_event) hub.handle_(2, sleep, 2);
    else hub.status(true, 3, 4);
    assert(!hub.auto_active_ && fan.state && fan.preset == "Sleep");

    hub.request_speed(8);
    hub.tick();
    assert(fan.preset == "Sleep" && hub.tx.empty());
  }
}

int main() {
  test_panel_takeover_while_waiting();
  Hub h;TowerFan f(&h);h.set_fan(&f);
  f.set_supported_preset_modes({"Nature","Sleep","Turbo","Custom","Auto"});
  h.setup();h.request_speed(0);h.status(true,1,3);
  f.make_call().set_preset_mode("Auto").perform();h.drain();
  assert(h.auto_active_ && f.state && f.preset=="Auto");
  assert(h.tx.size()==2 && h.tx[0][2]==1 && h.tx[0][5]==0);
  h.status(false,1,3);h.settle();assert(!h.pending_ && f.state && f.preset=="Auto");
  // Idle, invalid temperature and unchanged speed produce no duplicate writes.
  h.tx.clear();h.tick();assert(h.tx.empty());
  h.set_auto_reflect_temperature(NAN);h.tick();assert(h.tx.empty());
  h.request_speed(3);h.tick();assert(h.tx.size()==3 && h.tx[0][2]==2 && h.tx[0][5]==5 && h.tx[0][6]==3);
  assert(h.tx[1][2]==1 && h.tx[1][5]==1);
  h.status(false,1,3);assert(f.state && f.preset=="Auto");
  h.status(true,5,3);h.settle();h.tx.clear();h.tick();assert(h.tx.empty());
  h.request_speed(0);h.tick();h.status(false,5,3);h.settle();h.tx.clear();
  // Native manual control wakes an idled motor and relinquishes ownership.
  f.make_call().set_speed(6).perform();h.drain();assert(!h.auto_active_);
  assert(h.tx[0][2]==1 && h.tx[0][5]==1 && h.tx[1][5]==1 && h.tx[1][6]==6);
  h.status(true,1,6);h.settle();h.tx.clear();
  h.request_speed(4);f.make_call().set_preset_mode("Auto").perform();h.drain();
  h.status(true,5,4);h.settle();h.tx.clear();
  // Panel mode or power changes win, with no command echo.
  const uint8_t panel[]={3,5};h.handle_(2,panel,2);
  assert(!h.auto_active_ && f.preset=="Sleep" && h.tx.empty());
  f.make_call().set_preset_mode("Auto").perform();h.drain();h.status(true,5,4);h.settle();h.tx.clear();
  const uint8_t off[]={0};h.handle_(1,off,1);assert(!h.auto_active_ && !f.state && h.tx.empty());
  // Explicit Off while idle cancels Auto; later temperature changes cannot wake it.
  h.request_speed(0);f.make_call().set_state(true).set_preset_mode("Auto").perform();h.drain();
  h.status(false,5,4);h.settle();f.make_call().set_state(false).perform();h.drain();
  h.status(false,5,4);h.settle();h.tx.clear();h.request_speed(8);h.tick();assert(!f.state && h.tx.empty());
  // Queue backpressure does not consume a policy update.
  f.make_call().set_state(true).set_preset_mode("Auto").perform();h.drain();h.status(true,5,8);h.settle();
  h.tx.clear();for(int i=0;i<10;i++)h.send_value(0xF0,0);
  h.request_speed(2);h.test_intervals["auto"]();assert(h.auto_last_==8);h.drain();h.tx.clear();h.tick();
  assert(h.auto_last_==2 && !h.tx.empty());h.status(true,5,2);h.settle();
  // Link timeout freezes the policy; a fresh link reapplies it once.
  h.tx.clear();test_now+=31000;h.loop();h.request_speed(7);h.tick();assert(h.tx.empty());
  h.status(false,1,1);assert(f.preset=="Auto");h.tick();assert(h.auto_last_==7);
  h.status(true,5,7);h.settle();
  // Restored Auto can idle without sending an unconditional power-on first.
  Hub boot;TowerFan restored(&boot);boot.set_fan(&restored);
  restored.set_supported_preset_modes({"Nature","Sleep","Turbo","Custom","Auto"});
  fan::FanRestoreState saved;saved.state=true;saved.preset_mode=4;saved.speed=4;restored.test_restore=saved;
  boot.setup();boot.request_speed(0);boot.status(false,1,1);boot.loop();boot.drain();
  boot.settle();boot.tick();assert(restored.state && restored.preset=="Auto" && boot.auto_active_);
  for(const auto &frame:boot.tx)assert(!(frame[2]==1 && frame[5]==1));

  struct TestNumber : AutoTemperature {
    using AutoTemperature::AutoTemperature;
    using AutoTemperature::control;
    using AutoTemperature::preference_;
  };
  Hub thresholds;
  TowerFan fan(&thresholds);
  TestNumber start(&thresholds, false), full_speed(&thresholds, true);
  binary_sensor::BinarySensor reflected;
  thresholds.set_fan(&fan);
  thresholds.set_auto_temperature_number(&start, false);
  thresholds.set_auto_temperature_number(&full_speed, true);
  thresholds.set_auto_reflect_active(&reflected);
  thresholds.setup();
  assert(start.state == 22.0f && full_speed.state == 28.0f && !reflected.state);
  start.control(24.0f);
  full_speed.control(30.0f);
  full_speed.control(24.0f);
  start.control(31.0f);
  assert(start.state == 24.0f && full_speed.state == 30.0f);
  uint8_t saved_temperature;
  assert(start.preference_.load(&saved_temperature) && saved_temperature == 48);
  assert(full_speed.preference_.load(&saved_temperature) && saved_temperature == 60);
  thresholds.status(false, 5, 4);
  thresholds.set_auto_reflect_temperature(23.5f);
  fan.make_call().set_state(true).set_preset_mode("Auto").perform();
  thresholds.tick();
  assert(reflected.state && fan.state && fan.preset == "Auto" && thresholds.tx.empty());
  thresholds.set_auto_reflect_temperature(30.0f);
  const auto last_reflect = test_now;
  thresholds.tick();
  assert(thresholds.tx.front()[5] == 5 && thresholds.tx.front()[6] == 8);
  thresholds.status(true, 5, 8);
  thresholds.settle();
  thresholds.tx.clear();

  test_now = last_reflect + 299999;
  thresholds.status(true, 5, 8);
  thresholds.loop();
  assert(reflected.state);
  thresholds.set_auto_reflect_temperature(30.0f);
  ++test_now;
  thresholds.loop();
  assert(reflected.state);
  test_now += 300000;
  thresholds.status(true, 5, 8);
  thresholds.loop();
  thresholds.tick();
  assert(!reflected.state && fan.preset == "Auto" && thresholds.tx.empty());
  thresholds.set_auto_reflect_temperature(23.0f);
  thresholds.tick();
  assert(reflected.state && thresholds.tx.front()[2] == 1 && thresholds.tx.front()[5] == 0);

}
