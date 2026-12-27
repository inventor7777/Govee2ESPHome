#include "govee_h7122/govee_h7122.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7122;
struct Device:GoveeH7122 {using GoveeH7122::handle_;};
static void drain(Device &d){for(int n=0;n<16;n++){test_now+=151;d.loop();}}
int main(){
 Device d;PurifierFan fan(&d);d.set_fan(&fan);
 uint8_t status[]={1,1,1,0,0,0,0,10,1,0,0};d.handle_(0xF2,status,11);
 // HA includes state=ON when adjusting speed on an already running appliance.
 const uint8_t levels[]={1,5,16,20,23,26,30,33,36,39,42,46,50};
 assert(fan.get_traits().count==13);
 for(int speed=1;speed<=13;speed++){
  d.tx.clear();fan.make_call().set_state(true).set_speed(speed).perform();drain(d);
  assert(d.tx.size()==3&&d.tx[0][2]==2&&d.tx[0][5]==6);
  assert(d.tx[1][2]==9&&d.tx[1][4]==1&&d.tx[1][5]==levels[speed-1]&&d.tx[2][2]==0xF1);
  status[1]=2;status[2]=levels[speed-1];d.handle_(0xF2,status,11);
  assert(fan.speed==speed&&fan.preset.empty());
 }
 const char *presets[]={"Low","Medium","High","Sleep","Auto"};
 for(uint8_t i=0;i<5;i++){
  d.tx.clear();fan.make_call().set_state(true).set_preset_mode(presets[i]).perform();drain(d);
  assert(d.tx.size()==2&&d.tx[0][2]==2&&d.tx[0][5]==i+1);
  status[1]=i<3?1:i==3?4:3;status[2]=i<3?i+1:2;
  d.handle_(0xF2,status,11);assert(fan.preset==presets[i]&&fan.speed==0);
 }
 status[1]=2;status[2]=2;d.handle_(0xF2,status,11);assert(fan.speed==0&&fan.preset.empty());
 d.tx.clear();fan.make_call().set_state(false).perform();drain(d);
 assert(d.tx.size()==2&&d.tx[0][2]==1&&d.tx[0][5]==0);
 status[0]=0;d.handle_(0xF2,status,11);d.tx.clear();
 fan.make_call().set_state(true).set_speed(2).perform();drain(d);
 assert(d.tx.size()==4&&d.tx[0][2]==1&&d.tx[0][5]==1&&d.tx[1][2]==2&&d.tx[1][5]==6);
 assert(d.tx[2][2]==9&&d.tx[2][5]==5);
 // Entering Custom needs both writes plus a query: reject the whole operation
 // if only two queue slots remain, rather than changing mode without speed.
 d.tx.clear();for(int i=0;i<8;i++)d.send(0xF0);
 fan.make_call().set_speed(13).perform();drain(d);assert(d.tx.size()==8);
}
