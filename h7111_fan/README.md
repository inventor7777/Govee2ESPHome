# Govee H7111 Mini Fan

The `govee_h7111` component controls the stock fan controller, with eight speeds, oscillation, display sleep and a shutdown timer.

Connect the controller to an ESPHome [UART bus](https://esphome.io/components/uart/) at **9600 baud, 8N1**.
The example uses PA14 for TX and PA13 for RX.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: h7111_fan/components
    components: [govee_h7111]

uart:
  tx_pin: PA14
  rx_pin: PA13
  baud_rate: 9600

binary_sensor:
  - platform: status
    id: govee_node_status
    internal: true

govee_h7111:
  id: fan_hub
  status_id: govee_node_status
  update_interval: 5s
  custom_output: !lambda |-
    return 1;  // Speed 1, oscillation off.

fan:
  - platform: govee_h7111
    id: mini_fan
    name: Fan
    restore_mode: RESTORE_DEFAULT_OFF
```

## Component

### Configuration variables

- **id** (*Optional*, ID): ID of this component, for use in lambdas and actions.
- **status_id** (*Required*, ID): [ESPHome Status](https://esphome.io/components/binary_sensor/status/)
  binary sensor.
  Drives the Wi-Fi icon. The driver follows the controller’s display feedback and
  restores the icon after an MCU reconnect.
- **uart_id** (*Optional*, ID): The UART bus to use. Required when more than one
  UART bus is configured.
- **custom_output** (*Required*, lambda): Called every second while Custom is
  active, powered On and controller status is fresh. Receives
  `uint32_t elapsed_seconds` since Custom was selected. Return a speed `1`–`8`
  in the low nibble, with bit `0x10` set to enable oscillation. For example,
  `return 3 | 0x10;` selects speed 3 with oscillation. Return `-1` to hold the
  current output. Invalid values are rejected and duplicate outputs are suppressed.
- **update_interval** (*Optional*, time): Status polling interval. Defaults to `5s`.
  Allowed range: **1s–10s**, inclusive; `never` is not supported.

## Entity platforms

Add the platform examples you need to the starter YAML. Merge entries under
the same key, such as `binary_sensor`.
Entity platforms use `govee_h7111_id` (*Optional*, ID) to select their parent
component. Omit it when there is only one `govee_h7111` component. Each entity
accepts the standard options and actions of its native ESPHome platform.

Grouped platform entries also accept an optional **id** for YAML `!extend`
merging. This identifies the group, not the parent component or a child entity.

## Fan

Exactly one fan entity is required. It supports power, eight speed levels and
oscillation. Presets are `Nature`, `Sleep`, `Turbo`, `Custom` and `Auto`. Setting
a speed selects manual operation.
Panel changes are reflected in the fan entity.

### Configuration variables

- **govee_h7111_id** (*Optional*, ID): Parent component.
- **restore_mode** (*Optional*): Native fan restore mode. Defaults to `NO_RESTORE`.
  Restored state is applied after fresh controller feedback.
- All other options from [Fan](https://esphome.io/components/fan/).

In Auto, the fan entity stays On while output `0` idles the motor. Use
`motor_running` to observe the controller's motor-power status. Turning the fan
Off or selecting a manual speed or another preset leaves Auto.

### AutoReflect

Select the **Auto** fan preset to use room temperature. The fan starts at speed
1 at **Auto Start Temperature** and reaches speed 8 at **Auto Full-Speed
Temperature**. Speed steps on the way down use 0.5 °C hysteresis.

With the [shared AutoReflect package](../README.md#autoreflect-package), enter
the source in **AutoReflect Sensor Entity ID** on the Home Assistant device
page. Use **AutoReflect Sensor Unit** to auto-detect the unit or override it.
Clearing the field stops the external input.

You can also call the action from a Celsius sensor. Add a heartbeat if you want
unchanged readings to keep the override active:

```yaml
filters:
  - heartbeat:
      period: 2min
      optimistic: true
on_value:
  - govee_h7111.auto_reflect:
      temperature_c: !lambda return x;
```

Valid readings from −10 to 45 °C renew the five-minute timeout. An expired or
invalid reading clears **AutoReflect Active**. The fan holds its last output
until a valid reading arrives. Selecting a different mode on the panel takes
over even while Auto is waiting for its first reading.

## Switch

```yaml
switch:
  - platform: govee_h7111
    display_sleep:
      name: Display Sleep
```

### Configuration variables

- **display_sleep** (*Optional*, switch): Enables display sleep when On.

Each nested entity accepts all options from the native
[switch](https://esphome.io/components/switch/) platform.

Switches support native **restore_mode** (default `DISABLED`). With `DISABLED`,
ESPHome follows controller feedback. Other restore modes are applied after the
first valid controller status. The `inverted` option is not supported.

## Number

```yaml
number:
  - platform: govee_h7111
    auto_start_temperature:
      name: Auto Start Temperature
    auto_full_speed_temperature:
      name: Auto Full-Speed Temperature
    shutdown_timer:
      name: Shutdown Timer
```

### Configuration variables

- **auto_start_temperature** (*Optional*, number): Temperature for speed 1.
  Defaults to 22 °C.
- **auto_full_speed_temperature** (*Optional*, number): Temperature for speed 8.
  Defaults to 28 °C.
- **shutdown_timer** (*Optional*, number): Shutdown timer in minutes, `0`–`1440`,
  step `1`; `0` cancels it. Configuration category.

Auto temperatures restore across reboots. Both can be set from 10 to 40 °C in
0.5 °C steps. The start temperature must be lower than the full-speed
temperature.

Each nested entity accepts all options from the native
[number](https://esphome.io/components/number/) platform.

## Binary Sensor

```yaml
binary_sensor:
  - platform: govee_h7111
    connected:
      name: MCU Connected
    motor_running:
      name: Motor Running
    auto_reflect_active:
      name: AutoReflect Active
    display_visible:
      id: display_raw

  - platform: template
    name: Display
    icon: mdi:monitor
    lambda: |-
      if (!id(display_raw).has_state()) return {};
      return id(display_raw).state && id(mini_fan).state;
```

### Configuration variables

- **connected** (*Optional*, binary sensor): Valid controller status; expires
  after 30 seconds without a full report. Connectivity device class, diagnostic category.
- **motor_running** (*Optional*, binary sensor): Controller-reported motor power,
  not a measured RPM. Running device class, diagnostic category.
- **auto_reflect_active** (*Optional*, binary sensor): A valid external room
  temperature is available. Diagnostic category.
- **display_visible** (*Optional*, binary sensor): Inverse of the controller's
  display-suppression flag. Internal by default. The **Display** template above
  combines this raw feedback with the fan's On state.

Each nested entity accepts all options from the native
[binary sensor](https://esphome.io/components/binary_sensor/) platform.

## Text Sensor

```yaml
text_sensor:
  - platform: govee_h7111
    mcu_firmware_version:
      name: MCU Firmware Version
    mcu_hardware_version:
      name: MCU Hardware Version
```

### Configuration variables

- **mcu_firmware_version** (*Optional*, text sensor): Firmware version reported by the controller.
- **mcu_hardware_version** (*Optional*, text sensor): Hardware version reported by the controller.

Each nested entity accepts all options from the native
[text sensor](https://esphome.io/components/text_sensor/) platform.

## Event

```yaml
event:
  - platform: govee_h7111
    controller_event:
      name: Controller Event
```

### Configuration variables

- **controller_event** (*Optional*, event): Emits `binding_started`, `test_started`,
  `test_advanced` or `factory_reset` when reported by the controller. The event
  itself does not execute a Wi-Fi pairing or factory-reset automation.

Each nested entity accepts all options from the native
[event](https://esphome.io/components/event/) platform.

## Actions

These actions can be used in ESPHome automations. **id** (*Optional*, ID) selects
the `govee_h7111` component; omit it when there is only one. Action values marked
*templatable* accept lambdas. Standard fan, switch and number actions operate
on the corresponding entity IDs.

### `govee_h7111.wifi_icon` action

Sends an explicit Wi-Fi icon command. For normal operation, the driver
updates the icon automatically from `status_id`.

- **mode** (*Required*, templatable): `"off"`, `connecting`, `connected`, `binding_started`, or `binding_stopped`.
  An enum lambda returns its numeric value: `0` Off, `1` Connecting, `2` Connected, `3` Binding Started, `4` Binding Stopped.
- **id** (*Optional*, ID): Parent component.

Binding commands enter or leave the controller's pairing indication. They can
change panel behavior; they are not general-purpose blink effects.

### `govee_h7111.set_output` action

Sends a mode and speed without switching appliance power On. It releases the
component's Custom/Auto output ownership; use native fan actions for ordinary
power and preset control.

```yaml
button:
  - platform: template
    name: Set Normal Speed 3
    on_press:
      - govee_h7111.set_output:
          mode: normal
          speed: 3
```

- **id** (*Optional*, ID): Parent component.
- **mode** (*Required*, templatable): `normal`, `nature`, `sleep`, `turbo` or
  `controlled`. Enum lambdas use numeric values `1`–`5`, respectively.
- **speed** (*Optional*, templatable, integer): `1`–`8`, defaults to `1`.
  Used by Normal and Controlled; other modes select their own output.

### `govee_h7111.test_mode` action

Sends a factory test-mode value. Some modes blink the display or lock the panel.

```yaml
button:
  - platform: template
    name: Send Test Mode
    on_press:
      - govee_h7111.test_mode:
          value: 0
```

- **id** (*Optional*, ID): Parent component.
- **value** (*Required*, templatable, integer): `0`–`255`.

## References

- [H7111 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7111/UART.md)
