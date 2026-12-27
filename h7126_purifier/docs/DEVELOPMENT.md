# H7126 development notes

See the model protocol reference for framing, commands and captures.
[H7126 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7126/UART.md)

Use the model's own status layout. Keep Panel Interaction separate from filter
and motor faults. Temporary wake and Display Sleep have separate entities.
YAML owns software schedules, display visibility and the Wi-Fi indicator.

## Host tests

From the Govee component collection root, run `sh tests/run-purifiers.sh`.
