#include "../components/govee_h7111/protocol.h"
#include <cassert>
#include <vector>
using namespace esphome::govee_h7111;
int main(){
 uint8_t frame[26];const uint8_t speed[]={5,7};
 assert(make_frame(2,speed,2,frame)==8 && frame[1]==0x13 && frame[7]==0x78);
 assert(make_frame(1,nullptr,1,frame)==0);
 const uint8_t payload[]={1,5,7,1,43,0x40,0x82,0};
 make_frame(0xF2,payload,8,frame);frame[0]=0xAA;frame[13]=checksum(frame,13);
 Parser parser;int calls=0;
 auto accept=[&](uint8_t c,const uint8_t*d,size_t n){assert(c==0xF2 && n==8 && d[2]==7);++calls;};
 for(int i=0;i<13;i++)parser.feed(frame[i],accept);
 assert(!calls && parser.waiting_for_checksum());parser.feed(frame[13],accept);assert(calls==1);
 parser.feed(0xAA,accept);parser.feed(0xFF,accept);
 // corruption followed by a complete frame must resynchronize.
 auto bad=std::vector<uint8_t>(frame,frame+14);bad[13]^=1;
 for(auto b:bad)parser.feed(b,accept);
 for(int i=0;i<14;i++)parser.feed(frame[i],accept);assert(calls==2);
 TxQueue q;for(int i=0;i<10;i++)assert(q.push(2,speed,2));assert(!q.push(2,speed,2));
 assert(q.ready(0));q.sent(0xFFFFFFF0);assert(!q.ready(0x10));assert(q.ready(0x60));
}
