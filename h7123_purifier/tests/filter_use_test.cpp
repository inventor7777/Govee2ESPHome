#include "govee_h7123/govee_h7123.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7123;
struct Device : GoveeH7123 { using GoveeH7123::handle_; };
int main() {
  Device d; sensor::Sensor counter; d.set_filter_use_counter(&counter);
  const uint32_t values[] = {0, 49, 50, 149, 150, 2000, 18050, 21650, 571469980, UINT32_MAX};
  for (uint32_t value : values) {
    uint8_t reply[] = {uint8_t(value >> 24), uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value), 0};
    d.handle_(0x16, reply, 4);
    assert(counter.state == float(value));
    counter.publish_state(123);
    for (size_t size : {0, 1, 2, 3, 5}) {
      d.handle_(0x16, reply, size);
      assert(counter.state == 123);
    }
  }
  d.set_filter_use_counter(nullptr);
  uint8_t reply[] = {0, 0, 7, 208}; d.handle_(0x16, reply, 4);
  assert(counter.state == 123);
}
