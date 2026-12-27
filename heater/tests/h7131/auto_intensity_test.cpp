#include "model_adapter.h"
#include <cassert>
using namespace esphome::govee_h7131;
int main() {
  constexpr float medium[] = {2, 1, .75, .5}, high[] = {4, 3, 2, 1};
  AutoIntensity policy;
  for (uint8_t response = 0; response < 4; ++response) {
    assert(policy.evaluate(true, medium[response] - .1f, 0, response, 1) == 1);
    assert(policy.evaluate(true, medium[response] + .1f, 0, response, 1) == 2);
    assert(policy.evaluate(true, medium[response] - .1f, 0, response, 2) == 2);
    assert(policy.evaluate(true, medium[response] - .3f, 0, response, 2) == 1);
    assert(policy.evaluate(true, high[response] + .1f, 0, response, 2) == 3);
    assert(policy.evaluate(true, high[response] - .1f, 0, response, 3) == 3);
    assert(policy.evaluate(true, high[response] - .3f, 0, response, 3) == 2);
  }
  assert(policy.evaluate(false, 5, 0, 1, 3) == 0);
  assert(policy.evaluate(true, NAN, 0, 1, 0) == 0);
  assert(policy.evaluate(true, 5, 0, 4, 0) == 0);
}
