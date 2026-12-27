# H7111 development notes

See the model protocol reference for framing, commands and captures.
[H7111 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7111/UART.md)

The Custom and Auto callbacks own policy. Keep logical Auto on while the motor
is idle. A manual speed selection exits Auto and wakes the motor. Restore state
only after the first fresh status report.

Output and power synchronization use a 1500 ms deadline and at most two
retries. Heartbeat and policy evaluation run independently of status polling.
The fixtures also exercise the Custom and Auto policies extracted from YAML.

## Host tests

From this component root, run `sh tests/run.sh`.
