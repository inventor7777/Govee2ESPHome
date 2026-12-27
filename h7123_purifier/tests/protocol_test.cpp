#include "../components/govee_h7123/protocol.h"
#include <cassert>
#include <vector>
using namespace esphome::govee_h7123;
int main() {
  assert(timer_minutes(0x80, 0x78) == 120);
  assert(timer_minutes(0x81, 0xE0) == 480);
  assert(timer_minutes(0x00, 0x78) == 120);  // Panel path, flag clear.
  assert(timer_minutes(0x01, 0xE0) == 480);
  assert(timer_minutes(0, 0) == 0);
  assert(timer_minutes(0x80, 0) == 0);
  uint8_t frame[26];
  for (uint16_t minutes : {0, 1, 7, 119, 120, 240, 480, 1440}) {
    const auto payload = encode_minutes(minutes);
    assert(timer_minutes(payload[0], payload[1]) == minutes);
    assert(make_frame(4, payload.data(), payload.size(), frame) == 8);
    assert(frame[2] == 4 && frame[4] == 2);
  }
  const auto cancel = encode_minutes(0);
  assert(make_frame(4, cancel.data(), cancel.size(), frame) == 8);
  assert(frame[5] == 0 && frame[6] == 0 && frame[7] == 0x6D);
  const auto two_hours = encode_minutes(120);
  make_frame(4, two_hours.data(), two_hours.size(), frame);
  assert(frame[5] == 0 && frame[6] == 0x78 && frame[7] == 0xE5);
  // Stock command 02 wire modes: speeds 1..3, Sleep=4, Auto=5.
  for (uint8_t mode : {1, 2, 3, 4, 5}) {
    assert(make_frame(2, &mode, 1, frame) == 7);
    assert(frame[2] == 2 && frame[4] == 1 && frame[5] == mode);
    assert(frame[6] == uint8_t(0x6A + mode));
  }
  const uint8_t manual[] = {1, 3};
  assert(make_frame(9, manual, 2, frame) == 8 && frame[7] == 0x76);
  assert(make_frame(1, nullptr, 1, frame) == 0);
  assert(make_frame(1, manual, 21, frame) == 0);
  // Full H7123 report: manual speed 3, locked, 120 minutes, lights on,
  // numeric air index 123, quality category 2, 60% filter, warning bit 1.
  const uint8_t status[] = {1,3,1,1,0x80,120,0x80,0,123,2,60,2};
  const size_t n = make_frame(0xF2, status, sizeof(status), frame);
  frame[0] = 0xAA; frame[n-1] = checksum(frame, n-1);
  Parser parser;
  int received = 0;
  auto accept = [&](uint8_t cmd, const uint8_t *data, size_t size) {
    assert(cmd == 0xF2 && size == 12);
    for (size_t i = 0; i < size; i++) assert(data[i] == status[i]);
    assert(timer_minutes(data[4], data[5]) == 120);
    received++;
  };
  for (uint8_t b : {0, 0xAA, 0, 0xAA, 0x12, 0, 0xFF, 0xFF}) parser.feed(b, accept);
  for (size_t i = 0; i < n; i++) parser.feed(frame[i], accept);
  assert(received == 1);
  frame[n-1] ^= 1;
  for (size_t i = 0; i < n; i++) parser.feed(frame[i], accept);
  assert(received == 1);
  TxQueue queue;
  assert(queue.ready(0) == nullptr);
  for (uint8_t i = 0; i < 10; i++) assert(queue.push(i, manual, 2));
  assert(!queue.push(99, manual, 2));
  assert(queue.ready(0)->data[2] == 0);
  queue.sent(0xFFFFFFF0);
  assert(queue.ready(0x53) == nullptr);
  assert(queue.ready(0x54)->data[2] == 1);
  for (int i = 1; i < 10; i++) {
    const uint32_t now = 0x54 + (i-1) * 100;
    assert(queue.ready(now)->data[2] == i);
    queue.sent(now);
  }
  assert(queue.ready(10000) == nullptr);
}
