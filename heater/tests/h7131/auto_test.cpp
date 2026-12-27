#include "model_adapter.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h7131;
using namespace esphome::climate;
class Heater : public GoveeH7131 { public:
 void reply(uint8_t command, const uint8_t *data, size_t length) {
   uint8_t frame[26];auto n=make_frame(command,data,length,frame);
   frame[0]=0xAA;frame[n-1]=checksum(frame,n-1);
   for(size_t i=0;i<n;i++) rx.push_back(frame[i]);
   loop();
 }
 void report(uint8_t *data) { reply(0xF2,data,14); }
 void drain() { for(int n=0;n<12;++n) { test_now+=150;loop(); } }
 size_t count(uint8_t cmd, int value=-1) const {
   size_t n=0;
   for(const auto &f:tx) if(f[2]==cmd && (value<0 || f[5]==value)) ++n;
   return n;
 }
};
// Supplies native-controller actions; deliberately does not reimplement its thermostat algorithm.
class Engine : public Climate { public:
 explicit Engine(Heater &h):h(h) {}
 Heater &h;ClimateAction demand=CLIMATE_ACTION_HEATING;
 void control(const ClimateCall &call) override {
   if(call.get_mode()) mode=*call.get_mode();
   if(call.get_target_temperature_low()) target_temperature_low=*call.get_target_temperature_low();
   if(call.get_target_temperature_high()) target_temperature_high=*call.get_target_temperature_high();
   if(call.get_fan_mode()) fan_mode=*call.get_fan_mode();
   action=mode==CLIMATE_MODE_OFF?CLIMATE_ACTION_OFF:mode==CLIMATE_MODE_FAN_ONLY?CLIMATE_ACTION_FAN:demand;
   if(action==CLIMATE_ACTION_HEATING) h.thermostat_heat();
   else if(action==CLIMATE_ACTION_FAN || action==CLIMATE_ACTION_COOLING) h.thermostat_fan();
   else h.thermostat_stop();
   publish_state();
 }
};
static void word(uint8_t *data, uint16_t value) { data[0]=value>>8;data[1]=value; }
int main() {
 Heater h;Engine engine(h);TestHeaterClimate ui(&h);
 ui.set_thermostat(&engine);h.set_climate(&ui);
 uint8_t state[]={0,3,0,0,0,0,0,0x1D,0x4C,0x1C,0x20,5,160,0};
 test_now=100;h.report(state);h.drain();h.tx.clear();
 // Auto fan selects staged heat based on temperature.
 ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).set_target_temperature_low(25).set_target_temperature_high(28).set_fan_mode(CLIMATE_FAN_AUTO).perform();
 h.drain();
 assert(h.count(2,5)==1 && h.count(1,1)==1 && h.count(9,0)==1 && h.count(9,2)==1);
 assert(h.count(0x15)==1);
 for(const auto &f:h.tx) if(f[2]==0x15) assert(be16(f.data()+5)==7700);
 state[0]=1;state[1]=5;state[2]=2;word(state+7,7700);h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_HEAT_COOL && engine.target_temperature_low==25);
 h.tx.clear();
 // MCU target reports cannot replace the ESPHome target; native idle sends 09=0.
 engine.demand=CLIMATE_ACTION_IDLE;word(state+7,6800);h.report(state);
 assert(engine.target_temperature_low==25 && ui.target_temperature_low==25);
 engine.action=CLIMATE_ACTION_IDLE;engine.publish_state();h.drain();
 assert(engine.mode==CLIMATE_MODE_HEAT_COOL && engine.target_temperature_low==25 && ui.target_temperature_low==25);
 assert(h.count(9,0)==1 && h.count(1)==0 && h.count(2)==0 && h.count(0x15)==1);
 state[2]=0;h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_HEAT_COOL && ui.action==CLIMATE_ACTION_IDLE);
 h.tx.clear();
 // HA setpoint changes reach the panel once; own ACK produces no echo or takeover.
 engine.demand=CLIMATE_ACTION_HEATING;
 ui.make_call().set_target_temperature_low(26).perform();h.drain();
 assert(h.count(0x15)==1 && h.count(9,3)==1 && h.count(1)==0 && h.count(2)==0);
 uint8_t ack[2];word(ack,target_raw(26));h.reply(0x15,ack,2);word(state+7,target_raw(26));state[2]=3;
 h.report(state);h.drain();
 assert(ui.mode != CLIMATE_MODE_HEAT && engine.target_temperature_low==26 && h.count(0x15)==1);
 auto sent=h.tx.size();engine.publish_state();h.drain();assert(h.tx.size()==sent);
 // Fixed output applies immediately during demand. Auto fan resumes staging.
 const ClimateFanMode fixed_fans[] = {CLIMATE_FAN_LOW, CLIMATE_FAN_MEDIUM, CLIMATE_FAN_HIGH};
 for (uint8_t level = 1; level <= 3; ++level) {
  h.tx.clear();
  ui.make_call().set_fan_mode(fixed_fans[level - 1]).perform();h.drain();
  assert(ui.fan_mode == fixed_fans[level - 1] && h.count(9, level + 0) == 1);
  assert(h.count(1) == 0 && h.count(2) == 0 && h.count(0x15) == 0);
 }
 h.tx.clear();
 engine.demand=CLIMATE_ACTION_IDLE;
 ui.make_call().set_fan_mode(CLIMATE_FAN_LOW).perform();h.drain();
 assert(ui.fan_mode==CLIMATE_FAN_LOW && h.count(9,0)==1 && h.count(9,1)==0);
 h.tx.clear();
 engine.demand=CLIMATE_ACTION_HEATING;
 ui.make_call().set_fan_mode(CLIMATE_FAN_AUTO).perform();h.drain();
 assert(ui.fan_mode==CLIMATE_FAN_AUTO && h.count(9,3)==1);
 // The upper setpoint is local to ESPHome. Fan demand uses the model's UART Auto output.
 h.report(state);h.drain();h.tx.clear();
 ui.make_call().set_target_temperature_high(29).perform();h.drain();
 assert(ui.target_temperature_high==29 && engine.target_temperature_high==29 && h.count(0x15)==0);
 ui.make_call().set_target_temperature_low(29).set_target_temperature_high(29).perform();h.drain();
 ui.make_call().set_target_temperature_high(24).perform();h.drain();
 assert(ui.target_temperature_low==26 && ui.target_temperature_high==29);
 engine.action=CLIMATE_ACTION_COOLING;engine.publish_state();h.drain();
 assert(ui.mode==CLIMATE_MODE_HEAT_COOL && ui.action==CLIMATE_ACTION_FAN && h.count(9,4)==1);
 assert(h.count(1)==0 && h.count(2)==0);
 // Idle cancels a heating demand still queued, without resetting appliance power.
 engine.action=CLIMATE_ACTION_IDLE;engine.publish_state();h.drain();h.tx.clear();state[2]=0;h.report(state);
 engine.action=CLIMATE_ACTION_HEATING;engine.publish_state();
 engine.action=CLIMATE_ACTION_IDLE;engine.publish_state();h.drain();
 assert(h.count(9,2)==0 && h.count(9,0)==1 && h.count(1)==0);
 // Panel Manual wins before sensor callbacks and remains immune to native updates.
 h.tx.clear();state[1]=2;h.report(state);h.drain();
 assert(ui.mode == CLIMATE_MODE_HEAT && ui.fan_mode==CLIMATE_FAN_MEDIUM && h.tx.empty());
 engine.make_call().set_mode(CLIMATE_MODE_HEAT).perform();h.drain();assert(h.tx.empty());
 // Panel Auto re-enables the controller with its remembered target and new temperature.
 engine.demand=CLIMATE_ACTION_IDLE;state[1]=5;word(state+7,7500);word(state+9,7600);
 h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_HEAT_COOL && engine.mode==CLIMATE_MODE_HEAT_COOL);
 assert(engine.target_temperature_low==26);
 assert(std::fabs(engine.current_temperature-celsius(7600))<0.001f);
 assert(h.count(0x15)==1 && h.count(1)==0 && h.count(9,0)==1);
 // An individual target reply also leaves ESPHome in charge, with no UART echo.
 h.tx.clear();word(ack,7200);h.reply(0x15,ack,2);h.drain();
 assert(ui.target_temperature_low==26 && h.count(0x15)==0);
 word(state+7,7200);
 // Explicit OFF bypasses demand/timers and sends one appliance OFF, not repeated idle.
 h.tx.clear();ui.make_call().set_mode(CLIMATE_MODE_OFF).perform();h.drain();
 assert(h.count(1,0)==1 && ui.mode==CLIMATE_MODE_OFF);
 state[0]=0;h.report(state);h.drain();engine.publish_state();h.drain();assert(h.count(1,0)==1);
 // Panel power-on with Auto already selected also re-enables climate.
 state[0]=1;h.report(state);h.drain();assert(ui.mode != CLIMATE_MODE_HEAT && engine.mode==CLIMATE_MODE_HEAT_COOL);
 // A fault cancels pending active output; clearing it does not resume heat.
 h.tx.clear();engine.demand=CLIMATE_ACTION_HEATING;
 ui.make_call().set_target_temperature_low(29).set_target_temperature_high(30).perform();
 state[13]=8;h.report(state);h.drain();
 assert(h.count(9,1)==0 && h.count(9,2)==0 && h.count(9,3)==0 && h.count(1,0)==1);
 assert(ui.mode==CLIMATE_MODE_OFF);
 state[13]=0;h.report(state);h.drain();assert(ui.mode==CLIMATE_MODE_OFF);
 // A target report cannot resume regulation after an acknowledged fault shutdown.
 state[0]=0;h.report(state);h.drain();
 engine.demand=CLIMATE_ACTION_IDLE;word(state+7,6800);h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_OFF && engine.target_temperature_low==29);
 // Fan-only leaves Auto demand and uses the stock fan mode request.
 h.tx.clear();ui.make_call().set_mode(CLIMATE_MODE_FAN_ONLY).perform();h.drain();
 assert(h.count(2,4)==1 && h.count(9)==0 && h.count(9,3)==0);
 state[1]=4;state[2]=3;h.report(state);h.drain();assert(ui.mode != CLIMATE_MODE_HEAT);
 // A target report while OFF cannot change the saved target or enable power.
 ui.make_call().set_mode(CLIMATE_MODE_OFF).perform();h.drain();state[0]=0;h.report(state);h.drain();
 h.tx.clear();word(state+7,7500);h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_OFF && ui.target_temperature_low==29 && h.count(1,1)==0);
 // Invalid target events do not change setpoint, and stale status inhibits all starts.
 const auto target=ui.target_temperature_low;word(ack,0xFFFF);h.reply(0x15,ack,2);
 assert(ui.target_temperature_low==target);
 test_now+=15000;h.loop();h.drain();h.tx.clear();
 ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).set_target_temperature_low(25).perform();h.drain();
 assert(ui.mode==CLIMATE_MODE_OFF && h.count(1,1)==0 && h.count(9,3)==0);

 // Automatic intensity uses the shared climate path and each model's wire encoding.
 {
  Heater a;Engine controller(a);TestHeaterClimate facade(&a);
  facade.set_thermostat(&controller);a.set_climate(&facade);
  uint8_t report[]={0,3,0,0,0,0,0,0x1D,0x4C,0x1A,0x90,5,160,0};
  test_now+=100;
  a.report(report);a.drain();a.tx.clear();
  facade.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).set_target_temperature_low(26).set_target_temperature_high(29).set_fan_mode(CLIMATE_FAN_AUTO).perform();a.drain();
  assert(a.count(9,3)==1);
  report[0]=1;report[1]=5;report[2]=3;
  word(report+7,target_raw(26));a.report(report);a.drain();a.tx.clear();
  word(report+9,target_raw(24));a.report(report);controller.publish_state();a.drain();
  assert(a.count(9,2)==0); // Hold the old level for at least30s.
  test_now+=30000;a.report(report);controller.publish_state();a.drain();
  assert(a.count(9,2)==1);
  a.tx.clear();controller.action=CLIMATE_ACTION_IDLE;controller.publish_state();a.drain();
  assert(a.count(9,0)==1); // Idle bypasses level hold.
  facade.make_call().set_mode(CLIMATE_MODE_HEAT).perform();a.drain();
  assert(facade.mode == CLIMATE_MODE_HEAT && facade.fan_mode!=CLIMATE_FAN_AUTO);
 }

 // Swing calls only change oscillation; panel feedback stays synchronized.
 {
  Heater a;Engine controller(a);TestHeaterClimate facade(&a);
  facade.set_thermostat(&controller);a.set_climate(&facade);
  uint8_t report[]={0,3,0,0,0,0,0,0x1D,0x4C,0x1A,0x90,5,160,0};
  test_now+=100;a.report(report);a.drain();a.tx.clear();
  facade.make_call().set_swing_mode(CLIMATE_SWING_HORIZONTAL).perform();a.drain();
  assert(a.count(3,1)==1 && a.count(1)==0 && a.count(2)==0 && a.count(9)==0);
  assert(facade.mode==CLIMATE_MODE_OFF);
  const uint8_t ack=1;a.reply(3,&ack,1);
  assert(facade.swing_mode==CLIMATE_SWING_HORIZONTAL);
  report[3]=1<<6;a.report(report);
  assert(facade.swing_mode==CLIMATE_SWING_HORIZONTAL);
  report[3]=0;a.report(report);
  assert(facade.swing_mode==CLIMATE_SWING_OFF);
  facade.make_call().set_mode(CLIMATE_MODE_HEAT).perform();a.drain();a.tx.clear();
  facade.make_call().set_swing_mode(CLIMATE_SWING_OFF).perform();a.drain();
  assert(facade.mode == CLIMATE_MODE_HEAT && a.count(3,0)==1 && a.count(1)==0 && a.count(2)==0 && a.count(9)==0);
 }
 // Panel Auto with an unset MCU target uses the remembered climate target.
 {
  Heater a;Engine controller(a);TestHeaterClimate facade(&a);
  facade.set_thermostat(&controller);a.set_climate(&facade);
  facade.make_call().set_target_temperature_low(23).perform();controller.fan_mode=CLIMATE_FAN_AUTO;
  controller.demand=CLIMATE_ACTION_IDLE;
  uint8_t report[]={0,5,0,0,0,0,0,0,0,0x1B,0x58,5,160,0};
  test_now+=100;a.report(report);a.drain();a.tx.clear();
  report[0]=1;report[13]=0x80; // Physical power button; not a fault.
  a.report(report);controller.publish_state();a.drain();
  assert(controller.mode==CLIMATE_MODE_HEAT_COOL && facade.mode==CLIMATE_MODE_HEAT_COOL);
  assert(controller.target_temperature_low==23 && facade.target_temperature_low==23);
  assert(a.count(1,0)==0 && a.count(0x15)==1 && a.count(2,5)==1);
  for(const auto &frame:a.tx) if(frame[2]==0x15) assert(be16(frame.data()+5)==target_raw(23));
  // Once acknowledged, later empty targets must not erase the selected target.
  report[13]=0;a.report(report);controller.publish_state();a.drain();
  assert(controller.mode==CLIMATE_MODE_HEAT_COOL && controller.target_temperature_low==23);
  // Panel power-off still takes priority.
  report[0]=0;a.report(report);a.drain();
  assert(controller.mode==CLIMATE_MODE_OFF && facade.mode==CLIMATE_MODE_OFF);
 }

 // Panel OFF is confirmed state, not another command: cancel queued heat without echo.
 {
  Heater a;Engine controller(a);TestHeaterClimate facade(&a);
  facade.set_thermostat(&controller);a.set_climate(&facade);
  uint8_t report[]={1,3,0,0,0,0,0,0x1D,0x4C,0x1B,0x58,5,160,0};
  test_now+=100;a.report(report);a.drain();a.tx.clear();
  facade.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).set_target_temperature_low(25).perform();
  report[0]=0;a.report(report);controller.publish_state();a.drain();
  assert(facade.mode==CLIMATE_MODE_OFF && controller.mode==CLIMATE_MODE_OFF);
  assert(a.count(1)==0 && a.count(9)==0 && a.count(2)==0);
  // A standalone power report also stops local demand without resetting MCU cooldown.
  report[0]=1;report[1]= 5;a.report(report);a.drain();a.tx.clear();
  uint8_t off=0;a.reply(1,&off,1);controller.publish_state();a.drain();
  assert(facade.mode==CLIMATE_MODE_OFF && controller.mode==CLIMATE_MODE_OFF);
  assert(a.count(1,0)==0 && a.count(9)==0);
 }

}
