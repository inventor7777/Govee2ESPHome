#include "govee_h7122/govee_h7122.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7122;
struct Device:GoveeH7122 {using GoveeH7122::handle_;};
int main(){
 Device d;PurifierFan fan(&d);d.set_fan(&fan);
 text_sensor::TextSensor timer;d.set_panel_timer(&timer);
 uint8_t status[]={1,1,1,0,0,0,0,10,1,0,0};
 auto check=[&](uint8_t mode,uint8_t hours,const char *expected){
  status[3]=mode;status[4]=status[5]=hours;d.handle_(0xF2,status,11);
  assert(timer.state==expected);
 };
 check(0,0,"Off");check(1,0,"On");check(2,0,"On");
 check(1,2,"2H");check(1,4,"4H");check(1,8,"8H");
 check(1,3,"Unknown");check(255,2,"Unknown");check(0,8,"Off");
 check(1,2,"2H");
 test_now+=60000;d.loop();assert(timer.state=="2H"); // No software countdown.
 // Truncated status cannot overwrite the last complete report.
 status[3]=0;d.handle_(0xF2,status,10);assert(timer.state=="2H");
}
