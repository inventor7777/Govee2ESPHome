#include "../components/govee_h7111/govee_h7111.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h7111;
class Hub: public GoveeH7111 {
 public:
  using GoveeH7111::handle_; using GoveeH7111::tx_; using GoveeH7111::custom_active_;
  using GoveeH7111::status_; using GoveeH7111::pending_;
  void drain() { while (tx_.free_slots()<10) {test_now+=101; loop();} }
};
class Sleep: public DisplaySleep { public: using DisplaySleep::DisplaySleep; using DisplaySleep::write_state; };
class Timer: public ShutdownTimer {public:using ShutdownTimer::ShutdownTimer;using ShutdownTimer::control;};
int main() {
 {
  Hub polling;TowerFan f(&polling);polling.set_fan(&f);polling.setup();
  assert(polling.test_intervals.count("status")==0);
  assert(polling.test_intervals.count("heartbeat")==1);
  polling.update();polling.drain();assert(polling.tx.size()==1 && polling.tx[0][2]==0xF1);
 }
 Hub hub; TowerFan fan(&hub); Sleep sleep(&hub); Timer timer(&hub); binary_sensor::BinarySensor connected, display;
 hub.set_fan(&fan); hub.set_display_sleep(&sleep); hub.set_shutdown_timer(&timer); hub.set_connected(&connected); hub.set_display_visible(&display);
 fan.set_supported_preset_modes({"Nature","Sleep","Turbo","Custom"});
 int custom=0x15; hub.set_custom_output([&](uint32_t){return custom;}); hub.setup();
 const uint8_t report[]={1,1,3,1,44,0x40,0x82,0}; hub.handle_(0xF2,report,8);
 assert(!display.state);
 assert(connected.state && fan.state && fan.speed==3 && fan.oscillating && sleep.state && timer.state==300);
 const uint8_t awake[]={2}, asleep[]={0x82};
 hub.handle_(7,awake,1);assert(display.state && sleep.state);
 hub.handle_(7,asleep,1);assert(!display.state && sleep.state);
 // Power and oscillation stay native fan controls; no mode write for oscillation alone.
 fan.make_call().set_oscillating(false).perform(); hub.drain();
 assert(hub.tx.front()[2]==3 && hub.tx.front()[5]==0 && hub.tx.back()[2]==0xF1);
 hub.tx.clear();
 fan.make_call().set_speed(8).perform();hub.drain();
 assert(hub.tx[0][2]==2 && hub.tx[0][5]==1 && hub.tx[0][6]==8);
 // Stale command ACK must not immediately undo the new speed.
 const uint8_t stale[]={1,3};hub.handle_(2,stale,2);assert(fan.speed==8);
 const uint8_t accepted[]={1,8};hub.handle_(2,accepted,2);test_now+=1600;hub.loop();assert(fan.speed==8);
 hub.tx.clear();
 fan.make_call().set_state(true).set_preset_mode("Custom").perform();hub.drain();
 assert(hub.custom_active_ && fan.preset=="Custom");
 const uint8_t custom_status[]={1,5,5,0,0,0x40,2,0};hub.handle_(0xF2,custom_status,8);
 hub.test_intervals["custom"]();hub.drain();
 const auto count=hub.tx.size();hub.test_intervals["custom"]();hub.drain();assert(hub.tx.size()==count);
 custom=0xFF;hub.test_intervals["custom"]();hub.drain();assert(hub.tx.size()==count);
 // A physical panel mode change takes ownership without echoing another command.
 test_now+=1600;hub.loop();const uint8_t panel[]={1,2};hub.handle_(2,panel,2);
 assert(!hub.custom_active_ && fan.preset.empty());
 timer.control(NAN);timer.control(1441);timer.control(1.5);assert(hub.tx_.free_slots()==10);
 timer.control(0);hub.drain();assert(hub.tx[hub.tx.size()-2][2]==4);
 hub.tx.clear();sleep.write_state(false);hub.drain();assert(hub.tx[0][5]==0);
 // Fresh real status gates restore; no guessed F2 response before status.
 Hub boot;TowerFan restored(&boot);boot.set_fan(&restored);restored.set_supported_preset_modes({"Nature","Sleep","Turbo","Custom"});
 fan::FanRestoreState saved;saved.state=true;saved.speed=4;saved.oscillating=true;restored.test_restore=saved;
 boot.setup();boot.handle_(0xF1,nullptr,0);boot.drain();assert(boot.tx[0][2]==0xF1);boot.tx.clear();
 boot.handle_(0xF2,report,8);boot.loop();boot.drain();assert(restored.state && restored.speed==4);
 // Retry stale ACKs, but never transmit indefinitely against controller feedback.
 Hub retry; TowerFan retry_fan(&retry);retry.set_fan(&retry_fan);retry.setup();
 retry.handle_(0xF2,report,8);retry_fan.make_call().set_speed(4).perform();retry.drain();
 assert(retry.tx.size()==2);
 for(int attempt=0;attempt<2;attempt++){test_now+=1600;retry.loop();retry.drain();}
 assert(retry.tx.size()==6);
 test_now+=1600;retry.loop();retry.drain();assert(retry.tx.size()==6 && retry_fan.speed==3);
 // Off retains desired speed/preset until next On, without waking the motor.
 const uint8_t off[]={0,1,3,0,0,0,0,0};retry.handle_(0xF2,off,8);retry.tx.clear();
 retry_fan.make_call().set_state(false).set_speed(7).perform();retry.drain();
 retry.handle_(0xF2,off,8);test_now+=1600;retry.loop();assert(!retry_fan.state && retry_fan.speed==7);
 test_now+=31000;hub.loop();assert(!connected.state);
}
