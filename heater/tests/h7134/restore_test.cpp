#include "govee_heater/govee_heater.h"
#include "yaml_policy_fixture.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_heater;
using namespace esphome::climate;
class Device : public GoveeHeater {
 public:
 using GoveeHeater::handle_;
 void report(const ModelConfig &m, uint8_t fault=0, uint8_t warnings=0, bool locked=false) {
  uint8_t data[15]{};data[1]=3;
  if (locked) data[m.flags]=1 << m.lock_bit;
  auto target=target_raw(23);data[m.target]=target>>8;data[m.target+1]=target;
  auto temp=fault==2?0xFFFF:target_raw(18);data[m.temperature]=temp>>8;data[m.temperature+1]=temp;
  data[m.runtime]=5;data[m.runtime+1]=160;data[m.warnings]=fault==1?1:warnings;
  handle_(0xF2,data,m.status_size);
 }
 void drain() { for(int i=0;i<10;++i){test_now+=151;loop();} }
};
class Engine : public Climate {
 public:
 explicit Engine(Device &d):d(d){} Device &d;
 void control(const ClimateCall &call) override {
  if(call.get_mode())mode=*call.get_mode();
  if(call.get_target_temperature_low())target_temperature_low=*call.get_target_temperature_low();
  if(call.get_target_temperature_high())target_temperature_high=*call.get_target_temperature_high();
  if(call.get_fan_mode())fan_mode=*call.get_fan_mode();
  action=mode==CLIMATE_MODE_HEAT_COOL?CLIMATE_ACTION_HEATING:CLIMATE_ACTION_OFF;
  publish_state();
 }
};
int main() {
 for(auto model:{Model::H7131,Model::H7134}) {
  const auto &m=model_config(model);
  {
   Device d;d.set_model(model);
   HeaterSwitch lock(&d,5);d.set_switch(5,&lock);
   lock.set_restore_mode(switch_::SWITCH_RESTORE_DEFAULT_OFF);lock.test_saved=true;
   d.setup();
   d.drain();assert(d.tx.empty());
   d.report(m);d.drain();
   int lock_writes=0;
   for (const auto &frame : d.tx) {
    if (frame[2]==5) { ++lock_writes;assert(frame[5]==1); }
   }
   assert(lock_writes==1 && lock.test_saved==true);
   d.tx.clear();d.report(m,0,0,true);d.drain();
   assert(d.tx.empty() && lock.state);
  }
  {
   Device d;d.set_model(model);
   d.setup();d.report(m);
   d.set_timer(120);d.start_heating();d.drain();
   bool timer_sent=false,power_sent=false;
   for (const auto &frame : d.tx) {
    if (frame[2]==4) timer_sent=true;
    if (frame[2]==1 && frame[5]==1) power_sent=true;
   }
   assert(timer_sent && power_sent);
  }
  for(auto mode:{CLIMATE_MODE_OFF,CLIMATE_MODE_HEAT,CLIMATE_MODE_FAN_ONLY,CLIMATE_MODE_HEAT_COOL}) {
   const auto fan = mode==CLIMATE_MODE_HEAT ? CLIMATE_FAN_HIGH : CLIMATE_FAN_AUTO;
   Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
   ui.set_thermostat(&engine);d.set_climate(&ui);
   HeaterSwitch display(&d,7);d.set_switch(7,&display);
   display.set_restore_mode(switch_::SWITCH_RESTORE_DEFAULT_OFF);
   display.test_saved=model==Model::H7131; // Opposite the helper's initial panel setting.
   ui.test_restore=ClimateDeviceRestoreState{mode,fan,CLIMATE_SWING_HORIZONTAL,23,false,0,27};
   d.setup();
   engine.publish_state();d.thermostat_heat();d.drain();
   assert(d.tx.empty()); // No commands before valid MCU status.
   assert(ui.test_restore->mode==mode && ui.test_restore->target_temperature_high==27);
   d.handle_(0xF2,nullptr,0);assert(d.tx.empty()); // Malformed feedback cannot release restoration.
   d.test_timeouts.at("initial_query")();d.drain();
   for(auto &f:d.tx)assert(f[2]!=1); // Query first: do not start MCU cooldown before restoration.
   d.report(m);d.drain();
   auto sent=d.tx.size();d.test_timeouts.at("initial_query")();d.drain();
   for(size_t i=sent;i<d.tx.size();++i)assert(d.tx[i][2]!=1); // Late startup query must not turn restored heat off.
   assert(ui.mode==mode && ui.fan_mode==fan);
   assert(ui.target_temperature_low==23 && ui.target_temperature_high==27 && ui.test_restore->mode==mode);
   assert(engine.mode==(mode==CLIMATE_MODE_HEAT_COOL?CLIMATE_MODE_HEAT_COOL:CLIMATE_MODE_OFF) && engine.target_temperature_low==23 && engine.target_temperature_high==27);
   bool power_on=false,level=false,swing=false,display_restored=false;
   for(auto &f:d.tx) {
    if(f[2]==1 && f[5]==1)power_on=true;
    if(f[2]==2 && f[5]==(mode==CLIMATE_MODE_FAN_ONLY?m.fan_mode:mode==CLIMATE_MODE_HEAT?3:m.auto_mode))level=true;
    if(f[2]==3 && f[5]==1)swing=true;
    if(f[2]==7 && f[5]==1)display_restored=true;
   }
   assert(power_on==(mode!=CLIMATE_MODE_OFF));
   if(mode!=CLIMATE_MODE_OFF)assert(level);
   assert(swing && display_restored);
   auto saved=*ui.test_restore;
   Device reboot;reboot.set_model(model);Engine engine2(reboot);TestHeaterClimate ui2(&reboot);
   ui2.set_thermostat(&engine2);reboot.set_climate(&ui2);ui2.test_restore=saved;
   reboot.setup();reboot.report(m);reboot.drain();
   assert(ui2.mode==mode && ui2.fan_mode==fan && ui2.target_temperature_low==23 && ui2.target_temperature_high==27);
  }
  // An invalid saved range leaves the heater off with the default setpoints.
  {
   Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
   ui.set_thermostat(&engine);d.set_climate(&ui);
   ui.test_restore=ClimateDeviceRestoreState{CLIMATE_MODE_HEAT_COOL,CLIMATE_FAN_MEDIUM,CLIMATE_SWING_OFF,27,false,0,26};
   d.setup();d.report(m);d.drain();
   assert(ui.mode==CLIMATE_MODE_OFF && ui.target_temperature_low==20 && ui.target_temperature_high==25);
   for(const auto &frame:d.tx)assert(!(frame[2]==1 && frame[5]==1));
  }
  // A fresh device without saved state also queries quietly; native startup OFF is not a command.
  {
   Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
   ui.set_thermostat(&engine);d.set_climate(&ui);d.setup();
   engine.publish_state();d.thermostat_stop();d.test_timeouts.at("initial_query")();d.drain();
   for(auto &f:d.tx)assert(f[2]!=1);
  }
  // Missing startup feedback cancels restoration; a later reply cannot restart heat.
  {
   Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
   ui.set_thermostat(&engine);d.set_climate(&ui);
   ui.test_restore=ClimateDeviceRestoreState{CLIMATE_MODE_HEAT,CLIMATE_FAN_HIGH,CLIMATE_SWING_OFF,23,false,0,27};
   d.setup();d.test_timeouts.at("initial_query")();d.drain();
   test_now+=15000;d.loop();d.drain();
   assert(!ui.restore_pending() && ui.mode==CLIMATE_MODE_OFF);
   d.report(m);d.drain();assert(ui.mode==CLIMATE_MODE_OFF);
   bool stopped=false;
   for(auto &f:d.tx) { assert(!(f[2]==1 && f[5]==1));if(f[2]==1 && f[5]==0)stopped=true; }
   assert(stopped);
   auto sent=d.tx.size();test_now+=15000;d.loop();d.drain();assert(d.tx.size()==sent);
  }
  // Faults and invalid temperatures cancel queued restoration before it can heat.
  for(uint8_t fault:{1,2}) {
   Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
   ui.set_thermostat(&engine);d.set_climate(&ui);
   ui.test_restore=ClimateDeviceRestoreState{CLIMATE_MODE_HEAT,CLIMATE_FAN_HIGH,CLIMATE_SWING_OFF,23,false,0,27};
   d.setup();d.report(m);d.report(m,fault);d.drain();
   assert(ui.mode==CLIMATE_MODE_OFF);
   bool stopped=false;
   for(auto &f:d.tx) { assert(!(f[2]==1 && f[5]==1));if(f[2]==1 && f[5]==0)stopped=true; }
   assert(stopped);
   auto sent=d.tx.size();d.report(m,fault);d.drain();assert(d.tx.size()==sent);
   d.report(m);d.drain();assert(ui.mode==CLIMATE_MODE_OFF);
  }
  for (auto mode : {CLIMATE_MODE_HEAT, CLIMATE_MODE_HEAT_COOL}) {
   Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
   binary_sensor::BinarySensor inhibited, auto_shutdown;
   d.set_fault(&inhibited);d.set_auto_shutdown(&auto_shutdown);
   ui.set_thermostat(&engine);d.set_climate(&ui);
   ui.test_restore=ClimateDeviceRestoreState{mode,CLIMATE_FAN_HIGH,CLIMATE_SWING_OFF,23,false,0,27};
   d.setup();d.report(m,0,WARNING_AUTO_SHUTDOWN);d.drain();
   assert(ui.mode==CLIMATE_MODE_OFF && auto_shutdown.state && !inhibited.state);
   for (const auto &frame : d.tx) assert(!(frame[2]==1 && frame[5]==1));
   auto call=ui.make_call();call.set_mode(CLIMATE_MODE_HEAT);call.perform();d.drain();
   bool power_on=false;
   for (const auto &frame : d.tx) if (frame[2]==1 && frame[5]==1) power_on=true;
   assert(power_on && auto_shutdown.state);
  }
  // Restoring ON cannot bypass a reported fault or restart after it clears.
  Device d;d.set_model(model);Engine engine(d);TestHeaterClimate ui(&d);
  ui.set_thermostat(&engine);d.set_climate(&ui);
  ui.test_restore=ClimateDeviceRestoreState{CLIMATE_MODE_HEAT,CLIMATE_FAN_HIGH,CLIMATE_SWING_OFF,23,false,0,27};
  d.setup();d.report(m,true);d.drain();
  assert(ui.mode==CLIMATE_MODE_OFF);
  d.report(m);d.drain();assert(ui.mode==CLIMATE_MODE_OFF);
  for(auto &f:d.tx)assert(!(f[2]==1 && f[5]==1));
 }
}
