#include "govee_h7123/govee_h7123.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7123;
struct Device : GoveeH7123 {using GoveeH7123::handle_;};
struct Fan : PurifierFan {using PurifierFan::PurifierFan; using PurifierFan::control;};
void drain(Device &d) {for(int i=0;i<12;i++){test_now+=101;d.loop();}}
int main(){
 Device d; Fan f(&d); d.set_fan(&f);
 assert(f.get_traits().count==15);
 const char *presets[]={"Low","Medium","High","Sleep","Auto"};
 for(int i=0;i<5;i++){
   fan::FanCall call;call.preset=presets[i]; f.control(call); drain(d);
   assert(d.tx[d.tx.size()-2][2]==2 && d.tx[d.tx.size()-2][5]==i+1);
   uint8_t mode=i+1;d.handle_(2,&mode,1);assert(f.preset==presets[i]);
 }
 for(int level : {1,8,15}){
   d.tx.clear();fan::FanCall call;call.speed=level;f.control(call);drain(d);
   assert(d.tx.size()==3 && d.tx[0][2]==2 && d.tx[0][5]==6);
   assert(d.tx[1][2]==9 && d.tx[1][5]==2 && d.tx[1][6]==level);
   uint8_t status[]={1,6,uint8_t(level),0,0,0,128,0,1,0,100,0};
   d.handle_(0xF2,status,sizeof(status));assert(f.speed==level && f.preset.empty());
 }
 uint8_t update[]={2,12};d.handle_(9,update,2);assert(f.speed==12);
 update[1]=16;d.handle_(9,update,2);assert(f.speed==12);
 update[0]=1;update[1]=2;d.handle_(9,update,2);assert(f.speed==12);
 for(int level : {0,16,257}){
   d.tx.clear();fan::FanCall call;call.speed=level;f.control(call);drain(d);
   assert(d.tx.size()==1 && d.tx[0][2]==0xF1);
 }
 // An explicit empty preset must still let a slider command select Custom.
 d.tx.clear();fan::FanCall call;call.preset="";call.speed=4;f.control(call);drain(d);
 assert(d.tx.size()==3 && d.tx[1][6]==4);
}
