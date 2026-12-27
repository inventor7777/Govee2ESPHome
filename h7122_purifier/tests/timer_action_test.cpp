#include "govee_h7122/govee_h7122.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7122;
static void drain(GoveeH7122 &device) {
  for (int n=0;n<16;n++) { test_now+=151;device.loop(); }
}
int main() {
  GoveeH7122 device;
  // Commands work before status is known and only send the verified UART flag.
  for (uint8_t enabled : {1, 0}) {
    device.tx.clear();device.send_timer_command(enabled);drain(device);
    assert(device.tx.size()==2);
    const auto &frame=device.tx[0];
    assert(frame.size()==7 && frame[0]==0x55 && frame[1]==0x12 && frame[2]==4);
    assert(frame[3]==0 && frame[4]==1 && frame[5]==enabled && frame[6]==108+enabled);
    assert(device.tx[1][2]==0xF1);
  }
}
