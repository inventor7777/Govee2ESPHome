#include "govee_h7126/protocol.h"
#include <cassert>
#include <vector>
#include <random>
using namespace esphome::govee_h7126;
int main(){
 uint8_t out[6],one=1;
 assert(make_frame(0xF1,&one,1,out)==4);
 assert((std::vector<uint8_t>(out,out+4)==std::vector<uint8_t>{0x55,0xF1,1,0x47}));
 assert(make_frame(0xF1,nullptr,0,out)==0);
 assert(make_frame(0xF1,nullptr,1,out)==0);
 assert(make_frame(0xFF,&one,1,out)==0);
 Parser p;int count=0;
 auto receive=[&](uint8_t cmd,const uint8_t *data,size_t size){assert(cmd==0xF2&&size==2&&data[0]==0x16&&data[1]==0x70);++count;};
 // Short wire format: AA,command,payload,additive checksum. No length bytes.
 const uint8_t frame[]={0xAA,0xF2,0x16,0x70,0x22};
 for(auto b:frame)p.feed(b,receive);assert(count==1);
 // Noise, bad checksum, unknown command, then recovery.
 for(auto b:{0x13,0xAA,0xFF,0xAA,0xF2,0x16,0x70,0x23})p.feed(b,receive);
 for(auto b:frame)p.feed(b,receive);assert(count==2);
 p.feed(0xAA,receive);p.feed(0xF2,receive);p.reset();
 for(auto b:frame)p.feed(b,receive);assert(count==3);
 // Exercise every metadata length with an independent wire encoder.
 for(const auto &c:COMMANDS){
  std::vector<uint8_t> f{0xAA,c.id};for(int i=0;i<c.rx;i++)f.push_back(i+1);
  unsigned sum=0;for(auto b:f)sum+=b;f.push_back(sum&255);
  Parser parser;int n=0;for(auto b:f)parser.feed(b,[&](uint8_t cmd,const uint8_t *data,size_t size){assert(cmd==c.id&&size==c.rx);for(int i=0;i<c.rx;i++)assert(data[i]==i+1);++n;});assert(n==1);
 }
 std::mt19937 rng(7126);for(int i=0;i<100000;i++)p.feed(rng()&255,[](uint8_t,const uint8_t*,size_t){});
 const uint8_t version[]={0x81,0x23};assert(version_text(version)=="1.02.03");
 TxQueue q;assert(q.push(0xF1,&one,1));assert(q.ready(0));q.sent(0);
 assert(q.push(0xF1,&one,1));assert(!q.ready(99)&&q.ready(100));q.sent(100);
 assert(!q.push(0xF1,nullptr,0));
 for(int i=0;i<10;i++)assert(q.push(0xF1,&one,1));assert(!q.push(0xF1,&one,1));
}
