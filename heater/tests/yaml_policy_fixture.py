"""Compile the live YAML policy in host tests, without an ESPHome compiler."""
from pathlib import Path
import os
import sys

config_dir = Path(os.environ.get("ESPHOME_CONFIG_DIR", Path(__file__).resolve().parents[4]))

def policy(path):
    text = path.read_text()
    block = text.split('    auto_mode_output: !lambda |-\n', 1)[1]
    lines = []
    for line in block.splitlines():
        if line and not line.startswith('      '):
            break
        lines.append(line[6:])
    return '\n'.join(lines).rstrip()

one = policy(config_dir / 'ESPHomePackages/Hardware/govee-h7131.yaml')
two = policy(config_dir / 'gr-heater.yaml')
assert one == two, 'Heater models must use the same intensity policy'
body = one.replace('const uint8_t level = id(heater_climate).auto_heat_level();\n', '')
body = body.replace('const size_t response = id(heater_auto_response).active_index().value_or(1);\n', '')
assert 'id(' not in body
Path(sys.argv[1]).write_text('''#pragma once
#include <cmath>
namespace esphome { namespace govee_heater {
// Test adapter: the current stage and select index are supplied by the harness.
class AutoIntensity {
 public:
  int evaluate(bool heating, float target, float current, size_t response, uint8_t level) {
''' + body + '''
  }
};
class TestHeaterClimate : public HeaterClimate {
 public:
  explicit TestHeaterClimate(GoveeHeater *parent) : HeaterClimate(parent) {
    set_auto_mode_output([this](bool heating, float target, float current) {
      return policy.evaluate(heating, target, current, 1, auto_heat_level());
    });
  }
  AutoIntensity policy;
};
} }
''')
print('Both heater YAML intensity policies match; generated host fixture')
