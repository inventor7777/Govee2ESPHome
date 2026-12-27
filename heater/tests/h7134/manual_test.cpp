#include "model_adapter.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7134;
using namespace esphome::climate;
class Heater : public GoveeH7134 { public:
 void report(uint8_t *data) {
   uint8_t frame[26];auto n=make_frame(0xF2,data,15,frame);
   frame[0]=0xAA;frame[n-1]=checksum(frame,n-1);
   for(size_t i=0;i<n;i++) rx.push_back(frame[i]);
   loop();
 }
 void drain() { for(int n=0;n<8;++n) { test_now+=80;loop(); } }
};
// Models the native controller's callbacks; its timers remain ESPHome's responsibility.
class Engine : public Climate { public:
 explicit Engine(Heater &h):h(h) {}
 Heater &h;
 void control(const ClimateCall &call) override {
   if(call.get_mode()) mode=*call.get_mode();
   if(call.get_target_temperature_low()) target_temperature_low=*call.get_target_temperature_low();
   if(call.get_target_temperature_high()) target_temperature_high=*call.get_target_temperature_high();
   if(mode==CLIMATE_MODE_HEAT_COOL) { action=CLIMATE_ACTION_HEATING;h.thermostat_heat(); }
   else if(mode==CLIMATE_MODE_FAN_ONLY) { action=CLIMATE_ACTION_FAN;h.thermostat_fan(); }
   else { action=CLIMATE_ACTION_OFF;h.thermostat_stop(); }
   publish_state();
 }
};
int main() {
 Heater h;Engine engine(h);TestHeaterClimate ui(&h);
 ui.set_thermostat(&engine);h.set_climate(&ui);
 uint8_t state[]={0,3,1,0x1D,0x4C,0x1B,0xF2,0,0xC0,0,0,0,5,160,0};
 test_now=100;h.report(state);
 ui.make_call().set_mode(CLIMATE_MODE_HEAT).set_fan_mode(CLIMATE_FAN_MEDIUM).perform();
 h.drain();state[0]=1;state[1]=2;h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_HEAT && ui.action==CLIMATE_ACTION_HEATING);
 auto sent=h.tx.size();
 unsigned published=0;
 ui.add_on_state_callback([&](Climate &) { ++published; });
 ui.make_call().set_fan_mode(CLIMATE_FAN_AUTO).perform();h.drain();
 assert(ui.fan_mode==CLIMATE_FAN_MEDIUM && published==1 && h.tx.size()==sent);
 // Delayed native callbacks cannot regain control or turn manual heat off.
 h.thermostat_stop();h.thermostat_heat();h.thermostat_fan();h.drain();
 assert(h.tx.size()==sent);
 ui.make_call().set_target_temperature_low(24).perform();h.drain();
 assert(h.tx.size()==sent); // Setpoint changes in Heat must not re-send power ON.
 ui.make_call().set_fan_mode(CLIMATE_FAN_HIGH).perform();h.drain();
 h.report(state);assert(ui.fan_mode==CLIMATE_FAN_HIGH); // An old status cannot undo a request.
 state[1]=3;h.report(state);assert(ui.fan_mode==CLIMATE_FAN_HIGH);
 h.set_level(2);h.drain(); // Optional level select uses this same driver path.
 state[1]=2;h.report(state);assert(ui.fan_mode==CLIMATE_FAN_MEDIUM);
 // Explicit OFF works despite the manual guard, and never repeats cooldown OFF.
 ui.make_call().set_mode(CLIMATE_MODE_OFF).perform();h.drain();
 state[0]=0;h.report(state);h.drain();sent=h.tx.size();
 h.report(state);h.thermostat_heat();h.drain();
 assert(ui.mode==CLIMATE_MODE_OFF && h.tx.size()==sent);
 // Explicit Thermostat is the only way back to temperature regulation.
 ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).perform();h.drain();
 state[0]=1;state[1]=4;state[3]=0x1E;state[4]=0x14;h.report(state);
 assert(ui.mode==CLIMATE_MODE_HEAT_COOL);
 // Our own level acknowledgement must not look like a panel takeover.
 ui.make_call().set_fan_mode(CLIMATE_FAN_LOW).perform();h.drain();
 state[1]=4;h.report(state);assert(ui.mode != CLIMATE_MODE_HEAT);
 // Unexpected panel level wins, with no compensating mode or power write.
 h.drain();sent=h.tx.size();state[1]=2;h.report(state);h.drain();
 assert(ui.mode == CLIMATE_MODE_HEAT && ui.fan_mode==CLIMATE_FAN_MEDIUM && h.tx.size()==sent);
 h.thermostat_stop();h.thermostat_heat();h.drain();assert(h.tx.size()==sent);
 // Panel/timer power OFF must disable both control paths and cancel queued starts.
 state[0]=0;h.report(state);h.drain();sent=h.tx.size();
 h.thermostat_heat();h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_OFF && h.tx.size()==sent);
 // Panel power ON at the same level is still a detectable takeover.
 state[0]=1;h.report(state);assert(ui.mode==CLIMATE_MODE_HEAT);
 // A fault always stops manual heat and does not resume it when cleared.
 state[14]=8;h.report(state);h.drain();
 assert(ui.mode==CLIMATE_MODE_OFF && ui.action==CLIMATE_ACTION_OFF);
 state[14]=0;h.report(state);assert(ui.mode==CLIMATE_MODE_OFF);
 test_now+=15000;h.loop();assert(ui.mode==CLIMATE_MODE_OFF);
 ui.make_call().set_mode(CLIMATE_MODE_HEAT).perform();assert(ui.mode==CLIMATE_MODE_OFF);
 // Old status in flight is not a panel event; a persistent mode mismatch is.
 Heater delayed;Engine delayed_engine(delayed);TestHeaterClimate delayed_ui(&delayed);
 delayed_ui.set_thermostat(&delayed_engine);delayed.set_climate(&delayed_ui);
 state[0]=0;state[1]=3;delayed.report(state);
 delayed_ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).perform();delayed.drain();
 delayed.report(state);assert(delayed_ui.mode != CLIMATE_MODE_HEAT);
 state[0]=1;state[1]=2;delayed.report(state);assert(delayed_ui.mode != CLIMATE_MODE_HEAT);
 test_now+=2100;delayed.report(state);
 assert(delayed_ui.mode == CLIMATE_MODE_HEAT && delayed_ui.fan_mode==CLIMATE_FAN_MEDIUM);
 // Panel Auto now reclaims the native thermostat, rather than leaving it manual.
 state[1]=4;delayed.report(state);delayed.drain();
 assert(delayed_ui.mode != CLIMATE_MODE_HEAT && delayed_engine.mode==CLIMATE_MODE_HEAT_COOL);
}
