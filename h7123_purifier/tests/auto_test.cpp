#include "govee_h7123/govee_h7123.h"
#include <cassert>
#include "h7123_yaml_auto.h"
using namespace esphome;
using namespace esphome::govee_h7123;
struct Device : GoveeH7123 { using GoveeH7123::handle_; };
void drain(Device &d) { for (int i = 0; i < 16; i++) { test_now += 101; d.loop(); } }
int main() {
  Device d; PurifierFan fan(&d); d.set_fan(&fan);
  d.set_auto_mode_output(yaml_auto_output);
  text_sensor::TextSensor quality; d.set_air_quality(&quality);
  uint8_t status[] = {1, 5, 0, 0, 0, 0, 128, 0, 10, 0, 100, 0};
  const uint8_t outputs[] = {4, 1, 2, 3, 4};
  const char *labels[] = {"Excellent", "Good", "Moderate", "Poor", "Preprocessing"};
  for (uint8_t category = 0; category < 5; category++) {
    d.tx.clear(); status[9] = category;
    d.handle_(0xF2, status, sizeof(status)); drain(d);
    assert(quality.state == labels[category]);
    assert(d.tx.size() == 1);
    assert(d.tx[0][2] == 9 && d.tx[0][5] == 1 && d.tx[0][6] == outputs[category]);
    d.handle_(0xF2, status, sizeof(status)); drain(d);
    assert(d.tx.size() == 1); // Polling unchanged state must not repeat output writes.
    assert(fan.preset == "Auto" && fan.speed == 0);
  }
  for (uint8_t category : {5, 255}) {
    d.tx.clear(); status[9] = category;
    d.handle_(0xF2, status, sizeof(status)); drain(d); assert(d.tx.empty());
    assert(quality.state == "Unknown");
  }
  status[9] = 3;
  for (uint8_t mode : {1, 2, 3, 4, 6}) {
    d.tx.clear(); status[1] = mode;
    d.handle_(0xF2, status, sizeof(status)); drain(d); assert(d.tx.empty());
  }
  status[1] = 5; status[0] = 0;
  d.handle_(0xF2, status, sizeof(status)); drain(d); assert(d.tx.empty());
  status[0] = 1;
  // Queue saturation retries rather than marking the output as delivered.
  for (int i = 0; i < 10; i++) d.send_value(0xF0, 0);
  d.handle_(0xF2, status, sizeof(status)); drain(d);
  assert(d.tx.size() == 11 && d.tx.back()[2] == 9 && d.tx.back()[6] == 3);
  // A pending user mode command invalidates the old Auto status.
  d.tx.clear(); d.send_value(0x02, 1); drain(d);
  assert(d.tx.size() == 1 && d.tx[0][2] == 2);
  status[1] = 1; d.handle_(0xF2, status, sizeof(status)); drain(d);
  assert(d.tx.size() == 1);
  status[1] = 5; d.handle_(0xF2, status, sizeof(status)); drain(d);
  assert(d.tx.size() == 2 && d.tx.back()[2] == 9);
  d.tx.clear(); test_now += 30001; d.loop(); drain(d); assert(d.tx.empty());
  d.handle_(0xF2, status, sizeof(status)); drain(d);
  assert(d.tx.size() == 1 && d.tx[0][2] == 9); // Reconnect reapplies output.
  // YAML may use other state; invalid values never leak onto the wire.
  for (int requested : {-1, 0, 5, 257, 2}) {
    Device custom; PurifierFan custom_fan(&custom); custom.set_fan(&custom_fan);
    custom.set_auto_mode_output([&requested](uint8_t category) {
      assert(category == 3); return requested;
    });
    custom.handle_(0xF2, status, sizeof(status)); drain(custom);
    assert(custom.tx.size() == (requested == 2 ? 1 : 0));
    if (requested == 2) assert(custom.tx[0][6] == 2);
  }
  Device missing; PurifierFan missing_fan(&missing); missing.set_fan(&missing_fan);
  missing.handle_(0xF2, status, sizeof(status)); drain(missing);
  assert(missing.tx.empty());
}
