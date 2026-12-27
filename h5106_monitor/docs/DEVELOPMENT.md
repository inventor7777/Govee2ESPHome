# H5106 development notes

See the model protocol reference for framing, commands and captures.
[H5106 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H5106/UART.md)

Decode measurements from the first sensor record in full status. Later
records carry settings. Keep measurement and connection freshness tied to
full status.

Display edits merge with a fresh complete profile. A timed-out write clears
pending edits and requests new status. Clock sync reserves both writes
together and resolves the timezone at the supplied date.

LibreTiny's driver ring needs `LT_SERIAL_BUFFER_SIZE=4096` for history bursts.
The parser retains incomplete frames for delayed tails and can resynchronize
to a complete valid frame after an idle gap.

## Host tests

From this component root, run `sh tests/run.sh`.
