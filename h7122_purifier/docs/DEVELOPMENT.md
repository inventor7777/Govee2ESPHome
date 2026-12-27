# H7122 development notes

See the model protocol reference for framing, commands and captures.
[H7122 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7122/UART.md)

Keep filter warning and expiration separate. Panel Timer reports the selected
duration or a custom indication. Cancel and custom timer enable are write-only.
The stock controller owns Auto. Restore fan and switch policy after fresh
status, and keep software timers and indicator policy in YAML.

## Host tests

From the Govee component collection root, run `sh tests/run-purifiers.sh`.
