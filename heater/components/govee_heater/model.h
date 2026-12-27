#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome { namespace govee_heater {
constexpr uint8_t WARNING_AUTO_SHUTDOWN = 0x02;
enum class Model { H7131, H7134 };
struct ModelConfig {
  Model model;
  const char *name;
  uint8_t status_size, temperature, target, timer, runtime, warnings, flags, display_flags;
  uint8_t swing_bit, lock_bit, display_bit, auto_mode, fan_mode, heat_offset, auto_fan_output;
  uint16_t target_min, timer_mask, timer_step, packet_interval;
  uint8_t fault_mask;
};
inline const ModelConfig &model_config(Model model) {
  static constexpr ModelConfig H7131{
    Model::H7131, "H7131",
    14, 9, 7, 5, 11, 13, 3, 3,    // Status size and temperature/target/timer/runtime/warnings/flags offsets.
    6, 7, 4, 5, 4, 0, 4,             // Swing/lock/display bits, Auto/Fan modes, heat offset, Auto fan output.
    4000, 0x7FFF, 1, 150, 0x1D    // Minimum target, timer mask/step, TX spacing, stock power-on fault mask.
  };
  static constexpr ModelConfig H7134{
    Model::H7134, "H7134",
    15, 5, 3, 10, 12, 14, 7, 8,
    1, 0, 6, 4, 5, 1, 1,
    4100, 0x3FFF, 60, 80, 0x0D
  };
  return model == Model::H7134 ? H7134 : H7131;
}
} }
