#include "model_adapter.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h7134;
class Display : public HeaterSwitch { public: using HeaterSwitch::HeaterSwitch; using HeaterSwitch::write_state; };
class Heater : public GoveeH7134 { public:
 bool fresh() const { return have_status_; }
 void report(const uint8_t *data) {
   uint8_t frame[26];auto n=make_frame(0xF2,data,15,frame);
   frame[0]=0xAA;frame[n-1]=checksum(frame,n-1);
   for(size_t i=0;i<n;i++) rx.push_back(frame[i]);
   loop();
 }
};
int main() {
 {
  Heater polling;polling.setup();
  assert(polling.test_intervals.count("status")==0);
  assert(polling.test_intervals.count("heartbeat")==1);
  polling.update();test_now=100;polling.loop();test_now=200;polling.loop();
  assert(polling.tx.size()==2 && polling.tx[0][2]==0xF1 && polling.tx[1][2]==0x16);
 }
 Heater h;sensor::Sensor temp;binary_sensor::BinarySensor fault;
 Display display(&h,7);h.set_switch(7,&display);
 binary_sensor::BinarySensor visible;h.set_display_visible(&visible);
 h.set_temperature(&temp);h.set_fault(&fault);
 sensor::Sensor cutoff;h.set_cutoff_remaining(&cutoff);
 ShutdownTimer timer(&h);h.set_shutdown_timer(&timer);
 uint8_t state[]={0,3,1,0x1D,0x4C,0x1B,0xF2,0,0xC0,0,0,0,5,160,0};
 test_now=100;h.report(state);assert(cutoff.state==1440);
 assert(timer.state==0);
 state[10]=0x40;state[11]=120;h.report(state);assert(timer.state==120);
 state[11]=119;h.report(state);assert(timer.state==119);
 state[10]=0;h.report(state);assert(timer.state==0); // Disabled flag overrides the old remaining minutes.
 state[11]=0;
 state[12]=5;state[13]=71;h.report(state);assert(cutoff.state==1351);
 state[12]=5;state[13]=161;h.report(state);assert(cutoff.state==1351); // Reject >1440.
 state[12]=0;state[13]=0;h.report(state);assert(cutoff.state==0);
 // Desired display bit7 is independent of actual visibility bit6.
 assert(!display.state && visible.state); // C0: desired ON, lit.
 state[8]=0x80;state[7]=0x80;h.report(state);assert(!display.state && !visible.state);
 state[8]=0x40;state[7]=0;h.report(state);assert(display.state && visible.state); // Temporary wake.
 state[8]=0;h.report(state);assert(display.state && !visible.state); // Sleep again.
 // Processing a frame advances the clock after loop() captures its timestamp.
 assert(h.fresh() && !fault.state && std::isfinite(temp.state));
 h.set_level(3);h.loop();assert(h.tx.empty());
 h.stop();h.stop();h.loop();
 assert(h.tx.size()==1 && h.tx[0][2]==1 && h.tx[0][5]==0);
 test_now+=5000;h.stop();h.loop();assert(h.tx.size()==1);
 // Persistent faults must not continuously restart an already requested cooldown.
 state[14]=8;h.report(state);test_now+=5000;h.report(state);
 assert(h.tx.size()==1 && fault.state);
 // A new panel power-on rearms stop handling, even after a previous OFF.
 state[14]=0;state[0]=1;h.report(state);
 assert(!h.stop_requested());
 h.stop();test_now+=80;h.loop();assert(h.tx.size()==2);
 // The appliance accepts whole-hour timer settings; cancellation preserves flags.
 state[0]=0;h.report(state);test_now+=80;h.loop();h.tx.clear();
 h.set_timer(7);h.loop();assert(h.tx.empty());
 h.set_timer(120);test_now+=80;h.loop();
 assert(h.tx.size()==1 && h.tx[0][2]==4 && h.tx[0][5]==0x40 && h.tx[0][6]==120);
 // Display Sleep ON requests desired display OFF; disabling sleep keeps it ON.
 for(int i=0;i<4;++i) {test_now+=80;h.loop();} h.tx.clear();
 display.write_state(true);test_now+=80;h.loop();
 assert(h.tx.size()==1 && h.tx[0][2]==7 && h.tx[0][5]==0);
 for(int i=0;i<4;++i) {test_now+=80;h.loop();} h.tx.clear();
 display.write_state(false);test_now+=80;h.loop();
 assert(h.tx.size()==1 && h.tx[0][2]==7 && h.tx[0][5]==1);
 // Staleness still inhibits heat and publishes unknown temperature.
 test_now+=15000;h.loop();assert(!h.fresh() && fault.state && std::isnan(temp.state));
 assert(std::isnan(cutoff.state));
 auto sent=h.tx.size();h.start_heating();test_now+=80;h.loop();assert(h.tx.size()==sent);

  // Retain every possible delayed tail, and recover from a stray header.
  {
    Heater uart;sensor::Sensor reading;uart.set_temperature(&reading);
    uint8_t packet[26];const size_t size=make_frame(0xF2,state,15,packet);
    packet[0]=0xAA;packet[size-1]=checksum(packet,size-1);
    for(size_t split=1;split<size;split++) {
      Heater delayed;sensor::Sensor sample;delayed.set_temperature(&sample);
      for(size_t i=0;i<split;i++)delayed.rx.push_back(packet[i]);
      delayed.loop();test_now+=10000;delayed.loop();assert(std::isnan(sample.state));
      for(size_t i=split;i<size;i++)delayed.rx.push_back(packet[i]);
      delayed.loop();assert(std::isfinite(sample.state));
    }
    uart.rx.push_back(packet[0]);uart.loop();test_now+=501;
    for(size_t i=0;i<size-1;i++)uart.rx.push_back(packet[i]);
    uart.loop();assert(std::isnan(reading.state));test_now+=1000;
    uart.rx.push_back(packet[size-1]);uart.loop();assert(std::isfinite(reading.state));
  }
}
