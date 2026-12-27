#pragma once
#include "govee_heater/govee_heater.h"
#include "yaml_policy_fixture.h"
// Keep the established model fixtures unchanged while running the shared component.
namespace esphome { namespace govee_h7134 {
using namespace govee_heater;
inline const ModelConfig &fixture_model() { return model_config(Model::H7134); }
class GoveeH7134 : public GoveeHeater {
 public:
  GoveeH7134() { set_model(Model::H7134); }
};
inline bool valid_target(uint16_t raw) { return govee_heater::valid_target(raw, fixture_model()); }
inline bool valid_status(const uint8_t *data, size_t size) { return govee_heater::valid_status(data, size, fixture_model()); }
inline bool can_run(bool have, uint32_t age, uint16_t temp, uint8_t warnings) { return govee_heater::can_run(have, age, temp, warnings, fixture_model()); }
inline uint16_t timer_minutes(uint16_t word) { return govee_heater::timer_minutes(word, fixture_model()); }
inline std::array<uint8_t, 2> encode_timer(uint16_t minutes, uint16_t previous) { return govee_heater::encode_timer(minutes, previous, fixture_model()); }
class TxQueue : public govee_heater::TxQueue {
 public: TxQueue() { set_interval(fixture_model().packet_interval); }
};
} }
