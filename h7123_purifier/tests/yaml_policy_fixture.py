"""Expose the server YAML Auto lambda to the UART host test."""
from pathlib import Path
import sys

def policy(path):
    block = path.read_text().split('  auto_mode_output: !lambda |-\n', 1)[1]
    lines = []
    for line in block.splitlines():
        if line and not line.startswith('    '):
            break
        lines.append(line[4:])
    return '\n'.join(lines).rstrip()
Path(sys.argv[1]).write_text('#pragma once\ninline int yaml_auto_output(uint8_t category) {\n' + policy(Path(sys.argv[2])) + '\n}\n')
print('Generated H7123 Auto fixture from server YAML')
