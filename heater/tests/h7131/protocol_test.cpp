#include "model_adapter.h"
#include <cassert>
#include <cmath>
using namespace esphome::govee_h7131;
int main() {
  assert(std::fabs(celsius(7500) - 23.88889f) < 0.001f);
  assert(celsius(3200) == 0 && celsius(4100) == 5 && celsius(8600) == 30);
  assert(target_raw(5) == 4100 && target_raw(20) == 6800 && target_raw(30) == 8600);
  assert(!valid_target(3999) && valid_target(4100) && valid_target(8600) && !valid_target(8601));
  for (uint16_t raw = 4100; raw <= 8600; raw += 100) assert(target_raw(celsius(raw)) == raw);
  assert(!valid_temperature(0xFFFF) && !valid_temperature(1399));
  assert(can_run(true, 14999, 7500, 0));
  assert(!can_run(false, 0, 7500, 0));
  assert(!can_run(true, 15000, 7500, 0));
  assert(can_run(true, 1, 7500, 0x02));
  for (uint8_t fault : {1,4,8,16,3}) assert(!can_run(true, 1, 7500, fault));
  assert(!can_run(true, 1, 0xFFFF, 0));
  for (uint16_t minutes : {1,7,120,480,1440}) {
    const auto data = encode_timer(minutes, 0);
    assert(timer_minutes(be16(data.data())) == minutes);
    assert(be16(data.data()) == minutes);
  }
  const auto cancel = encode_timer(0, 0xC078);
  assert(be16(cancel.data()) == 0 && timer_minutes(be16(cancel.data())) == 0);
  const uint8_t status[] = {1,3,0,0xE0,0,0,120,0x1D,0x4C,0x1C,0x84,5,160,0};
  assert(valid_status(status, 14));
  assert(!valid_status(status, 13));
  auto invalid = std::array<uint8_t,14>{};
  std::copy(status,status+14,invalid.begin());
  invalid[0] = 2; assert(!valid_status(invalid.data(),14));
  invalid[0] = 1; invalid[7] = 0; assert(!valid_status(invalid.data(),14));
  invalid[8] = 0; assert(valid_status(invalid.data(),14)); // Panel leaves an unused setpoint at zero.
  uint8_t frame[26];
  const uint8_t off = 0;
  assert(make_frame(1,&off,1,frame) == 7 && frame[6] == 0x67);
  assert(make_frame(0xF1,nullptr,0,frame) == 6 && frame[5] == 0x56);
  assert(!make_frame(1,nullptr,1,frame));
  assert(!make_frame(1,status,21,frame));
  const auto n = make_frame(0xF2,status,14,frame);
  frame[0] = 0xAA; frame[n-1] = checksum(frame,n-1);
  Parser parser;
  int received = 0;
  auto accept = [&](uint8_t cmd, const uint8_t *data, size_t size) {
    assert(cmd == 0xF2 && valid_status(data,size));
    assert(timer_minutes(be16(data+5)) == 120);
    received++;
  };
  for (uint8_t b : {0,0xAA,0x12,0,0xAA,0x10,0,0xFF,0xFF}) parser.feed(b,accept);
  for (size_t i=0;i<n;i++) parser.feed(frame[i],accept);
  assert(received == 1);
  frame[n-1] ^= 1;
  for (size_t i=0;i<n;i++) parser.feed(frame[i],accept);
  assert(received == 1);
  esphome::govee_h7131::TxQueue queue;
  for (int i=0;i<10;i++) assert(queue.push(2,&off,1));
  assert(!queue.push(2,&off,1));
  queue.sent(0xFFFFFFF0);
  assert(queue.push(3,&off,1));
  queue.discard_control();
  queue.push_off();
  assert(!queue.ready(0x85));
  assert(queue.ready(0x86)->data[2] == 1);
  queue.sent(0x86);
  assert(queue.ready(0x11C)->data[2] == 3);
}
