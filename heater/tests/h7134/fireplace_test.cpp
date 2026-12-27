#include "model_adapter.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_h7134;
class Heater : public GoveeH7134 { public: using GoveeH7134::handle_; };
int main() {
  Heater h;
  event::Event light_button;
  uint8_t payload[] = {3, 3};
  h.handle_(0x08, payload, 1); // Optional event may be absent.
  h.set_light_button(&light_button);
  for (uint8_t value : {3, 3, 0x80, 0x80, 0, 0}) {
    payload[0] = value;
    h.handle_(0x08, payload, 1);
  }
  assert(light_button.events == (std::vector<std::string>{
      "toggle", "toggle", "turn_on", "turn_on", "turn_off", "turn_off"}));
  for (uint8_t value : {1, 2, 0x81, 0xFF}) {
    payload[0] = value;
    h.handle_(0x08, payload, 1);
  }
  payload[0] = 3;
  h.handle_(0x08, payload, 0);
  h.handle_(0x08, payload, 2);
  h.handle_(0x05, payload, 1); // Child lock must not emit a light event.
  uint8_t status[] = {0,3,1,0x1D,0x4C,0x1C,0x42,0,0xC0,0,0,0,5,0xA0,0};
  h.handle_(0xF2, status, sizeof(status));
  assert(light_button.events.size() == 6);
  assert(h.tx.empty()); // Reporting button events must not issue heater commands.
}
