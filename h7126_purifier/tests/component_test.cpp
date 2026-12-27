#include "govee_h7126/govee_h7126.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h7126;
class Device:public GoveeH7126 {public:using GoveeH7126::handle_;};
class Timer:public ShutdownTimer {public:using ShutdownTimer::ShutdownTimer;using ShutdownTimer::control;};
class Display:public DisplaySleep {public:using DisplaySleep::DisplaySleep;using DisplaySleep::write_state;};
void drain(Device &d){for(int i=0;i<20;i++){test_now+=101;d.loop();}}
int main(){
 Device d;PurifierFan f(&d);f.set_supported_preset_modes({"Sleep","Low","High"});d.set_fan(&f);Display sleep(&d);d.set_display_sleep(&sleep);
 binary_sensor::BinarySensor visible,connected,motor,warning,expired;
 event::Event panel_interaction;
 d.set_display_temporarily_awake(&visible);d.set_connected(&connected);d.set_motor_fault(&motor);
 d.set_panel_interaction(&panel_interaction);d.set_filter_warning(&warning);d.set_filter_expired(&expired);
 sensor::Sensor filter;d.set_filter_life(&filter);Timer timer(&d);d.set_shutdown_timer(&timer);
 text_sensor::TextSensor firmware,hardware;d.set_mcu_firmware_version(&firmware);d.set_mcu_hardware_version(&hardware);
 fan::FanRestoreState saved;saved.state=true;saved.speed=2;f.test_restore=saved;
 d.setup();drain(d);assert(d.tx.empty()); // Restore waits for status.
 uint8_t state[]={0x16,0};d.handle_(0xF2,state,2);drain(d);
 assert(connected.state&&d.tx.size()==3&&d.tx[0][1]==2&&d.tx[0][2]==0x26&&d.tx[1][1]==1&&d.tx[1][2]==1);
 d.tx.clear();state[0]=0x26;state[1]=0x70;d.handle_(0xF2,state,2);drain(d);
 assert(d.tx.empty()&&f.state&&f.speed==2&&visible.state&&sleep.state);
 state[1]=0x60;d.handle_(0xF2,state,2);assert(!visible.state&&sleep.state);
 state[1]=0xD7;d.handle_(0xF2,state,2);assert(motor.state&&panel_interaction.events.size()==1&&expired.state&&warning.state);
 state[1]=0xC0;d.handle_(0xF2,state,2);assert(panel_interaction.events.size()==2&&!motor.state&&!expired.state&&!warning.state);
 state[1]=0x40;d.handle_(0xF2,state,2);assert(!sleep.state&&!motor.state&&panel_interaction.events.size()==2);
 uint8_t v=1;d.handle_(7,&v,1);assert(sleep.state&&!visible.state);
 // Expired and near-expiry are distinct MCU flags; 0% need not set Warning.
 state[1]=0x41;d.handle_(0xF2,state,2);assert(expired.state&&!warning.state);
 state[1]=0x42;d.handle_(0xF2,state,2);assert(!expired.state&&warning.state);
 const char *names[]={"Sleep","Low","High"};
 for(int mode=1;mode<=3;mode++){
  state[0]=(mode<<4)|6;d.handle_(0xF2,state,2);assert(f.speed==mode&&f.preset==names[mode-1]);
  d.tx.clear();f.make_call().set_preset_mode(names[mode-1]).perform();drain(d);
  assert(d.tx.size()==2&&d.tx[0][1]==2&&d.tx[0][2]==((mode<<4)|6));
 }
 state[0]=0x46;d.handle_(0xF2,state,2);assert(f.speed==0&&f.preset.empty());
 state[0]=0x26;d.handle_(0xF2,state,2);
 for(int speed=1;speed<=3;speed++){
  d.tx.clear();f.make_call().set_speed(speed).perform();drain(d);
  assert(d.tx.size()==2&&d.tx[0][1]==2&&d.tx[0][2]==((speed<<4)|6));
 }
 d.tx.clear();f.make_call().set_state(false).perform();drain(d);assert(d.tx[0][1]==1&&d.tx[0][2]==0);
 d.tx.clear();timer.control(90);drain(d);assert(d.tx.size()==1&&d.tx[0][1]==4&&d.tx[0][2]==0&&d.tx[0][3]==90);
 uint8_t remaining[]={0,90};d.handle_(4,remaining,2);assert(timer.state==90);
 d.tx.clear();timer.control(0);drain(d);assert(d.tx[0][2]==0&&d.tx[0][3]==0);
 d.tx.clear();timer.control(NAN);timer.control(-1);timer.control(1441);timer.control(1.5f);drain(d);assert(d.tx.empty());
 sleep.write_state(true);drain(d);assert(d.tx[0][1]==7&&d.tx[0][2]==1);
 d.tx.clear();d.reset_filter_life();drain(d);assert(d.tx[0][1]==0x13&&d.tx[0][2]==0&&d.tx[1][1]==0x11&&d.tx[1][2]==1);
 v=60;d.handle_(0x11,&v,1);assert(filter.state==60);v=101;d.handle_(0x11,&v,1);assert(filter.state==60);
 uint8_t fw[]={0x81,0x23},hw[]={0x42,0x10};d.handle_(0xF7,fw,2);d.handle_(0xF7,hw,2);
 assert(firmware.state=="1.02.03"&&hardware.state=="2.01.00");
 state[0]=0xF6;d.handle_(0xF2,state,2);assert(f.speed==2); // Invalid report rejected.
 test_now+=30000;d.loop();assert(!connected.state);
}
