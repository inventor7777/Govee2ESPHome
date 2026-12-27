#include "govee_h5106/protocol.h"
#include <cassert>
#include <vector>
#include <cmath>
using namespace esphome::govee_h5106;
std::vector<uint8_t> frame(uint8_t cmd, const std::vector<uint8_t> &p) {
  std::vector<uint8_t> f={0x55,1,uint8_t(p.size()),uint8_t(p.size()>>8),0,0,cmd};
  f.insert(f.end(),p.begin(),p.end());uint8_t sum=0;for(auto v:f)sum+=v;f.push_back(sum);return f;
}
int main() {
  Parser parser; int count=0;
  const auto good=frame(0xC1,std::vector<uint8_t>(73,0));
  auto receive=[&](uint8_t c,const uint8_t *,size_t n){assert(c==0xC1&&n==73);count++;};
  parser.feed(0x00,receive);parser.feed(0xAA,receive);
  for(auto b:good)parser.feed(b,receive);
  assert(count==1);
  auto bad=good;bad.back()^=1;for(auto b:bad)parser.feed(b,receive);assert(count==1);
  // Oversize/truncated headers recover without allocating or overrunning the parser.
  for(auto b:std::vector<uint8_t>{0x55,1,0xff,0xff,0xff,0xff})parser.feed(b,receive);
  for(auto b:good)parser.feed(b,receive);assert(count==2);
  for(size_t i=0;i<10;i++)parser.feed(good[i],receive);parser.reset();
  for(auto b:good)parser.feed(b,receive);assert(count==3);
  for(auto b:good)parser.feed(b,receive);assert(count==4);
  Readings r;
  std::vector<uint8_t> data={0x09,0x2e,0,0,0,0,0,0,0,0x15,0xb8,0,0,0,0,0,0,0,0,12};
  assert(decode_readings(data.data(),data.size(),r));
  assert(std::abs(r.temperature-23.5f)<0.001f&&std::abs(r.humidity-55.6f)<0.001f&&r.pm25==12);
  assert(!decode_readings(data.data(),19,r));
  data[0]=0x33;data[1]=0x18;assert(!decode_readings(data.data(),20,r));
  data[0]=0;data[1]=0;assert(decode_readings(data.data(),20,r)&&r.temperature==0);
  data[0]=0xff;data[1]=0xff;data[9]=0xff;data[10]=0xff;
  assert(decode_readings(data.data(),20,r)&&std::isnan(r.temperature)&&std::isnan(r.humidity));
  data[0]=0xfc;data[1]=0x18;assert(decode_readings(data.data(),20,r)&&r.temperature==-10);
  const auto calendar=calendar_payload(39,46,12,30,10,2026,6);
  assert((calendar==std::array<uint8_t,8>{0x27,0x2e,0x0c,0x1e,0x0a,0xea,0x07,0x05}));
  assert(calendar_payload(0,0,0,1,11,2026,1).back()==7);
  assert((frame(0x82,{})==std::vector<uint8_t>{0x55,1,0,0,0,0,0x82,0xd8}));
  assert((frame(0xAC,{2})==std::vector<uint8_t>{0x55,1,1,0,0,0,0xac,2,5}));
}
