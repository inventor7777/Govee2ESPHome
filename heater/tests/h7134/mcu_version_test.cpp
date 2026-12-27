#include "model_adapter.h"
#include "govee_h7122/protocol.h"
#include "govee_h7123/protocol.h"
#include <cassert>

int main() {
  for (auto decode : {esphome::govee_h7122::mcu_version_text,
                      esphome::govee_h7123::mcu_version_text,
                      esphome::govee_h7134::mcu_version_text}) {
    const uint8_t firmware[]{1, 1, 0, 0x34};
    const uint8_t hardware[]{2, 1, 0, 4};
    const uint8_t heater[]{0, 1, 0, 6};
    const uint8_t largest[]{2, 255, 255, 255};
    assert(decode(firmware, 4) == "1.00.52");
    assert(decode(hardware, 4) == "1.00.04");
    assert(decode(heater, 4) == "1.00.06");
    assert(decode(largest, 4) == "255.255.255");
    for (size_t size : {0, 1, 2, 3, 5, 20}) assert(decode(firmware, size).empty());
    assert(decode(nullptr, 4).empty());
  }
}
