#include "govee_h7123/govee_h7123.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h7123;
struct Device : GoveeH7123 {using GoveeH7123::handle_;};
struct Wear : WearCoefficient {using WearCoefficient::WearCoefficient;using WearCoefficient::control;};
void drain(Device &d){for(int i=0;i<12;i++){test_now+=101;d.loop();}}
int main(){
 Device d;
 for(uint8_t selector=1;selector<=6;selector++){
  Wear w(&d,selector);d.set_wear_coefficient(selector,&w);
  for(uint8_t value : {0,100,250}){
   w.publish_state(12);d.tx.clear();w.control(value);drain(d);
   assert(w.state==12);
   assert(d.tx.size()==2 && d.tx[0][2]==0x1C && d.tx[0][5]==selector);
   assert(d.tx[0][6]==0 && d.tx[0][7]==value);
   assert(d.tx[1][2]==0x1D && d.tx[1][5]==selector);
   // No optimistic state; only a correctly sized, in-range MCU reply publishes.
   w.publish_state(12);uint8_t reply[]={selector,0,value};
   d.handle_(0x1D,reply,3);assert(w.state==value);
   w.publish_state(12);d.handle_(0x1C,reply,3);assert(w.state==value);
  }
  w.publish_state(12);
  for(float bad : {-1.f,251.f,100.5f,INFINITY,NAN}){
   d.tx.clear();w.control(bad);drain(d);assert(d.tx.empty());
  }
  uint8_t invalid[][3]={{selector,0,251},{selector,1,0},{0,0,100},{7,0,100}};
  for(auto &r:invalid){d.handle_(0x1D,r,3);assert(w.state==12);}
  uint8_t reply[]={selector,0,100};d.handle_(0x1D,reply,2);assert(w.state==12);
  d.set_wear_coefficient(selector,nullptr);
 }
 Wear invalid(&d,0);invalid.control(100);drain(d);assert(d.tx.empty());
}
