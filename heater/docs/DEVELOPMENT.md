# H7131 / H7134 development notes

See the model protocol references for framing, commands and captures.
[H7131 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7131/UART.md), [H7134 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7134/UART.md)

Use explicit model capabilities. The H7131 reports temporary panel wake and
has no local target adjustment. The H7134 reports display visibility and
local changes to the heating setpoint.

The climate entity synchronizes controller ownership and state with a native
thermostat. YAML selects the Auto response profile and heat intensity. Avoid
echoing panel Off commands, which can restart the H7134 cooldown. Restore
climate state after controller synchronization.

## Host tests

From this component root, run `sh tests/run.sh`.
