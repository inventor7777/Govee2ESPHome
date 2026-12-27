# H7123 development notes

See the model protocol reference for framing, commands and captures.
[H7123 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7123/UART.md)

Auto policy belongs in the YAML callback. The driver validates output and
synchronizes ownership with the controller. Emit a Panel Interaction event
for each flagged report. Derive overall display visibility in YAML.

Keep the filter-use counter in its weighted units. Reset Filter Life clears
use and leaves the wear coefficients in place. Put display rounding in YAML
and account for float32 precision at high counts.

## Host tests

From the Govee component collection root, run `sh tests/run-purifiers.sh`.
