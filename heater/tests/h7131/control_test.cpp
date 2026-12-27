#include "model_adapter.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_h7131;
struct Heater : GoveeH7131 {
  using GoveeH7131::handle_;
  void drain() { for (int n=0;n<12;n++) { test_now+=150; loop(); } }
};
int main() {
  Heater h;
  sensor::Sensor temperature;
  ShutdownTimer timer(&h);
  binary_sensor::BinarySensor fault;
  event::Event interaction;
  h.set_panel_interaction(&interaction);
  HeaterSwitch lock(&h,5), display(&h,7);
  event::Event light_button;
  h.set_temperature(&temperature); h.set_shutdown_timer(&timer); h.set_fault(&fault);
  h.set_switch(5,&lock); h.set_switch(7,&display);
  h.set_light_button(&light_button);
  uint8_t status[]={0,3,0,0xE0,0,0,7,0x1D,0x4C,0x1B,0xF2,5,160,0};
  test_now=100;
  h.start_heating(); h.drain(); assert(h.tx.empty());
  h.handle_(0xF2,status,sizeof(status));
  assert(!fault.state && std::fabs(temperature.state-celsius(7154))<0.001f);
  assert(timer.state==7 && lock.state && display.state);
  status[6]=6;h.handle_(0xF2,status,sizeof(status));assert(timer.state==6);
  status[6]=0;h.handle_(0xF2,status,sizeof(status));assert(timer.state==0);
  status[6]=7;
  assert(interaction.events.empty());
  status[13]=128;h.handle_(0xF2,status,sizeof(status));
  assert(interaction.events.size()==1 && !fault.state);
  status[13]=0;h.handle_(0xF2,status,sizeof(status));
  assert(interaction.events.size()==1 && interaction.events.back()=="interaction" && !fault.state);
  status[3]=0; status[4]=1; h.handle_(0xF2,status,sizeof(status));
  assert(!lock.state && !display.state && light_button.events == std::vector<std::string>{"toggle"});
  status[4]=0; h.handle_(0xF2,status,sizeof(status)); assert(light_button.events.size()==1);
  status[4]=1; h.handle_(0xF2,status,sizeof(status)); assert(light_button.events == (std::vector<std::string>{"toggle", "toggle"}));
  h.set_timer(37); h.drain();
  assert(h.tx.size()==2 && h.tx[0][2]==4 && h.tx[0][5]==0 && h.tx[0][6]==37);
  h.tx.clear(); h.set_timer(0); h.drain();
  assert(h.tx.size()==2 && h.tx[0][2]==4 && h.tx[0][5]==0 && h.tx[0][6]==0);
  h.tx.clear(); h.set_timer(1441); h.drain(); assert(h.tx.empty());
  const uint8_t actual_off_status[]={0,3,0,0,0,0,0,0,0,0x1B,0x58,5,160,0};
  h.handle_(0xF2,actual_off_status,sizeof(actual_off_status));
  assert(!fault.state && std::fabs(temperature.state-celsius(7000))<0.001f);
  h.handle_(0xF2,status,13); // Truncated status must not refresh readiness.
  for (uint8_t warning : {1,4,8,16}) {
    status[13]=warning; h.handle_(0xF2,status,sizeof(status)); h.drain();
    assert(fault.state); auto count=h.tx.size();
    h.start_heating(); h.drain(); assert(h.tx.size()==count);
  }
  status[13]=0; status[4]=0; h.handle_(0xF2,status,sizeof(status)); h.drain(); h.tx.clear();
  h.set_level(3); h.start_heating(); // A fault arriving before TX cancels the queued start.
  status[13]=8; h.handle_(0xF2,status,sizeof(status)); h.drain();
  assert(h.tx.size()==1 && h.tx[0][2]==1 && h.tx[0][5]==0);
  status[13]=0; h.handle_(0xF2,status,sizeof(status)); h.drain();
  assert(h.tx.size()==1); // Clearing a fault does not resume heating.
  test_now+=15000; h.loop(); assert(fault.state && std::isnan(temperature.state));
  // Observed UART0 sequence: the final checksum byte arrives with the next reply.
  {
    Heater delayed;sensor::Sensor sample;binary_sensor::BinarySensor inhibited;
    delayed.set_temperature(&sample);delayed.set_fault(&inhibited);
    uint8_t packet[26];const auto size=make_frame(0xF2,actual_off_status,14,packet);
    packet[0]=0xAA;packet[size-1]=checksum(packet,size-1);
    test_now+=100;
    for(size_t i=0;i<size-1;++i) delayed.rx.push_back(packet[i]);
    delayed.loop();test_now+=1000;delayed.loop();
    delayed.rx.push_back(packet[size-1]);delayed.loop();
    assert(!inhibited.state && std::fabs(sample.state-celsius(7000))<0.001f);
    // Incomplete packets still expire; old data cannot refresh the 15s status gate.
    packet[14]=0x1C;packet[15]=0x20;packet[size-1]=checksum(packet,size-1);
    for(size_t i=0;i<size-1;++i) delayed.rx.push_back(packet[i]);
    delayed.loop();test_now+=30001;delayed.loop();
    delayed.rx.push_back(packet[size-1]);delayed.loop();
    assert(std::isnan(sample.state));
    test_now+=15000;delayed.loop();
    assert(inhibited.state && std::isnan(sample.state));
  }


  // Retain every possible delayed tail, and recover from a stray header.
  {
    Heater uart;sensor::Sensor reading;uart.set_temperature(&reading);
    uint8_t packet[26];const size_t size=make_frame(0xF2,actual_off_status,14,packet);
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
