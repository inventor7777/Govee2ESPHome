#include "govee_h7122/protocol.h"
#include <cassert>
#include <vector>
using namespace esphome::govee_h7122;
int main() {
  Parser parser;
  unsigned received = 0;
  auto accept = [&](uint8_t command, const uint8_t *data, size_t size) {
    assert(command == 0xF2);
    for (size_t i = 0; i < size; i++) assert(data[i] == i);
    received++;
  };
  uint8_t frame[26], payload[20];
  for (size_t i = 0; i < 20; i++) payload[i] = i;
  for (size_t size = 0; size <= 20; size++) {
    const size_t n = make_frame(0xF2, payload, size, frame);
    assert(n == size + 6 && frame[3] == 0 && frame[4] == size);
    frame[0] = 0xAA; frame[n - 1] = checksum(frame, n - 1);
    parser.feed(0x00, accept); parser.feed(0xAA, accept);
    for (size_t i = 0; i < n; i++) parser.feed(frame[i], accept);
    assert(received == size + 1);
  }
  assert(make_frame(1, payload, 21, frame) == 0);
  assert(make_frame(1, nullptr, 1, frame) == 0);
  const size_t n = make_frame(0xF2, payload, 11, frame);
  frame[0] = 0xAA; frame[n - 1] = checksum(frame, n - 1);
  frame[n - 1] ^= 1;
  for (size_t i = 0; i < n; i++) parser.feed(frame[i], accept);
  assert(received == 21);
  for (uint8_t byte : {0xAA, 0x12, 0xF2, 0xFF, 0xFF}) parser.feed(byte, accept);
  parser.feed(0xAA, accept); parser.feed(0x12, accept); parser.reset();
  frame[n - 1] ^= 1;
  for (int repeat = 0; repeat < 2; repeat++)
    for (size_t i = 0; i < n; i++) parser.feed(frame[i], accept);
  assert(received == 23);
  const size_t power = make_frame(1, payload, 1, frame);
  assert(power == 7 && frame[6] == 0x69);
  TxQueue queue;
  assert(queue.ready(0) == nullptr);
  assert(!queue.push(1, nullptr, 1));
  uint8_t level = 3;
  assert(queue.push(1, payload, 1));
  assert(queue.push(2, &level, 1));
  level = 1;
  assert(queue.push(0xF1, nullptr, 0));
  assert(queue.ready(0)->data[2] == 1);
  queue.sent(0xFFFFFFF0);
  assert(queue.ready(0xFFFFFFF0) == nullptr);
  assert(queue.ready(0x85) == nullptr);
  assert(queue.ready(0x86)->data[2] == 2);
  assert(queue.ready(0x86)->data[5] == 3);
  queue.sent(0x86);
  assert(queue.ready(0x11B) == nullptr);
  assert(queue.ready(0x11C)->data[2] == 0xF1);
  queue.sent(0x11C);
  assert(queue.ready(1000) == nullptr);
  for (uint8_t i = 0; i < 10; i++) assert(queue.push(i, nullptr, 0));
  assert(!queue.push(99, nullptr, 0));
  for (uint8_t i = 0; i < 10; i++) {
    const uint32_t now = 1000 + i * 150;
    assert(queue.ready(now)->data[2] == i);
    queue.sent(now);
  }
  assert(queue.ready(10000) == nullptr);
}
