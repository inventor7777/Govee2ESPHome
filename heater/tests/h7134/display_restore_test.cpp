#include "govee_heater/govee_heater.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_heater;
using namespace esphome::switch_;
class Device : public GoveeHeater {
 public:
 using GoveeHeater::handle_;
 void report(const ModelConfig &m,bool desired) {
  uint8_t data[15]{};data[1]=3;
  auto target=target_raw(23);data[m.target]=target>>8;data[m.target+1]=target;
  auto temp=target_raw(18);data[m.temperature]=temp>>8;data[m.temperature+1]=temp;
  if(m.model==Model::H7134)data[m.display_flags]=desired?0x40:0x80; // Actual visibility is independent.
  else data[m.display_flags]=desired?0x20:0;
  handle_(0xF2,data,m.status_size);
 }
 void drain() {for(int i=0;i<12;++i){test_now+=151;loop();}}
};
static void expect_display(const Device &d,int expected,int value=0) {
 int count=0;for(auto &f:d.tx)if(f[2]==7){++count;assert(f[5]==value);}assert(count==expected);
}
int main() {
 for(auto model:{Model::H7131,Model::H7134}) {
  const auto &m=model_config(model);
  for(bool desired:{false,true}) {
   Device d;d.set_model(model);HeaterSwitch display(&d,7);d.set_switch(7,&display);
   display.set_restore_mode(SWITCH_RESTORE_DEFAULT_OFF);display.test_saved=desired;
   d.setup();d.test_timeouts.at("initial_query")();d.drain();expect_display(d,0);
   d.handle_(0xF2,nullptr,0);d.drain();expect_display(d,0);
   d.report(m,!desired);d.drain();
   expect_display(d,1,model==Model::H7134?!desired:desired);
   assert(display.test_saved==desired); // Initial MCU default cannot overwrite saved setting.
   d.tx.clear();d.report(m,desired);d.drain();
   assert(display.state==desired && display.test_saved==desired);expect_display(d,0);
   d.report(m,!desired);d.drain();expect_display(d,0); // No endless enforcement.
   assert(display.state==!desired && display.test_saved==!desired);
  }
  // Raw display reports are independent of the desired sleep setting.
  {
   Device d;d.set_model(model);HeaterSwitch display(&d,7);d.set_switch(7,&display);
   binary_sensor::BinarySensor visible;
   if(model==Model::H7131)d.set_display_temporarily_awake(&visible);
   else d.set_display_visible(&visible);
   uint8_t data[15]{};data[1]=3;
   auto target=target_raw(23);data[m.target]=target>>8;data[m.target+1]=target;
   auto temp=target_raw(18);data[m.temperature]=temp>>8;data[m.temperature+1]=temp;
   for (bool sleeping : {false,true}) for (bool awake : {false,true}) {
    data[m.display_flags]=(model==Model::H7131 ? (sleeping?0x20:0) : (sleeping?0:0x80))
        | (awake?(1<<m.display_bit):0);
    d.handle_(0xF2,data,m.status_size);
    assert(display.state==sleeping && visible.state==awake);
   }
  }
  // Already matching settings and DISABLED require no write.
  for(auto mode:{SWITCH_RESTORE_DEFAULT_OFF,SWITCH_RESTORE_DISABLED}) {
   Device d;d.set_model(model);HeaterSwitch display(&d,7);d.set_switch(7,&display);
   display.set_restore_mode(mode);display.test_saved=true;d.setup();
   d.report(m,mode==SWITCH_RESTORE_DEFAULT_OFF);d.drain();expect_display(d,0);
  }
  // Native fallback and ALWAYS modes also choose the initial requested state.
  for(auto mode:{SWITCH_RESTORE_DEFAULT_OFF,SWITCH_RESTORE_DEFAULT_ON,SWITCH_ALWAYS_OFF,SWITCH_ALWAYS_ON}) {
   bool desired=mode==SWITCH_RESTORE_DEFAULT_ON||mode==SWITCH_ALWAYS_ON;
   Device d;d.set_model(model);HeaterSwitch display(&d,7);d.set_switch(7,&display);
   display.set_restore_mode(mode);d.setup();d.report(m,!desired);d.drain();
   expect_display(d,1,model==Model::H7134?!desired:desired);
  }
 }
}
