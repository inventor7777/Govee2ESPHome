#include "govee_h7122/govee_h7122.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7122;
struct Device:GoveeH7122 {using GoveeH7122::handle_;};
static void drain(Device &d){for(int n=0;n<16;n++){test_now+=151;d.loop();}}
int main(){
 Device d;PurifierFan fan(&d);d.set_fan(&fan);
 sensor::Sensor pm25; text_sensor::TextSensor air;
 binary_sensor::BinarySensor expired,warning;
 d.set_pm25(&pm25);d.set_air_quality(&air);d.set_filter_expired(&expired);d.set_filter_warning(&warning);
 uint8_t status[]={1,3,1,0,0,0,0,40,1,0,0};
 const char *labels[]={"Excellent","Good","Moderate","Poor"};
 for(uint8_t i=0;i<4;i++){
  status[10]=i;status[9]=i|0x80;d.handle_(0xF2,status,11);
  assert(air.state==labels[i]&&pm25.state==40);
  assert(expired.state==bool(i&1)&&warning.state==bool(i&2));
 }
 status[10]=255;d.handle_(0xF2,status,11);assert(air.state=="Unknown");
 uint8_t value=255;d.handle_(0x14,&value,1);assert(pm25.state==255);
 status[9]=1;d.handle_(0xF2,status,11);
 d.reset_filter_life();drain(d);
 assert(d.tx.size()==2&&d.tx[0]==std::vector<uint8_t>({0x55,0x12,0x13,0,0,0x7A})&&d.tx[1][2]==0xF1);
 assert(expired.state); // The reset command does not optimistically clear MCU feedback.
 status[9]=0;d.handle_(0xF2,status,11);assert(!expired.state&&!warning.state);
 d.tx.clear();for(int i=0;i<9;i++)d.send(0xF0);
 d.reset_filter_life();drain(d);assert(d.tx.size()==9);
}
