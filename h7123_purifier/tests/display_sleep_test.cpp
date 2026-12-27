#ifdef TEST_H7122
#include "govee_h7122/govee_h7122.h"
namespace model = esphome::govee_h7122;
using Parent = model::GoveeH7122;
#else
#include "govee_h7123/govee_h7123.h"
namespace model = esphome::govee_h7123;
using Parent = model::GoveeH7123;
#endif
#include <cassert>
using namespace esphome;
class Device : public Parent {public: using Parent::handle_;};
class Switch : public model::PurifierSwitch {public: using model::PurifierSwitch::PurifierSwitch;using model::PurifierSwitch::write_state;};
static void drain(Device &d) {for(int i=0;i<16;++i){test_now+=151;d.loop();}}
int main() {
 Device d;model::PurifierFan fan(&d);d.set_fan(&fan);
 Switch sleep(&d,7);d.set_display_sleep(&sleep);
#ifndef TEST_H7122
 binary_sensor::BinarySensor visible;d.set_display_temporarily_awake(&visible);
#endif
 uint8_t status[12]={1,1,1,0,0,0,0,0,1,0,100,0};
#ifdef TEST_H7122
 constexpr size_t size=11;status[8]=1;
#else
 constexpr size_t size=12;status[6]=0x80;
#endif
 d.handle_(0xF2,status,size);assert(!sleep.state);drain(d);d.tx.clear();
 sleep.write_state(true);drain(d);
 assert(d.tx.size()==2 && d.tx[0][2]==7 && d.tx[0][5]==0);
 uint8_t value=0;d.handle_(7,&value,1);assert(sleep.state);
 d.tx.clear();sleep.write_state(false);drain(d);
 assert(d.tx.size()==2 && d.tx[0][2]==7 && d.tx[0][5]==1);
 value=1;d.handle_(7,&value,1);assert(!sleep.state);
#ifdef TEST_H7122
 status[8]=0;
#else
 status[6]=0;
#endif
 d.handle_(0xF2,status,size);assert(sleep.state);
#ifndef TEST_H7122
 // Desired display and temporary panel visibility are independent bits.
 for (uint8_t flags : {0x00, 0x40, 0x80, 0xC0}) {
   status[6]=flags;d.handle_(0xF2,status,size);
   assert(sleep.state == !(flags & 0x80));
   assert(visible.state == bool(flags & 0x40));
 }
 value=0;d.handle_(7,&value,1);assert(sleep.state && visible.state);
 binary_sensor::BinarySensor expired,warning;
 event::Event interaction;
 size_t interactions=0;
 d.set_panel_interaction(&interaction);d.set_filter_expired(&expired);d.set_filter_warning(&warning);
 for(uint8_t flags:{0x80,0x80,0x00,0x83}){
   status[11]=flags;d.handle_(0xF2,status,size);
   if(flags&0x80)++interactions;
   assert(interaction.events.size()==interactions);
   if(interactions)assert(interaction.events.back()=="interaction");
   assert(expired.state==bool(flags&1)&&warning.state==bool(flags&2));
 }
#endif
 // Lock commands retain their original polarity.
 d.tx.clear();Switch lock(&d,5);lock.write_state(true);drain(d);
 assert(d.tx[0][2]==5 && d.tx[0][5]==1);
}
