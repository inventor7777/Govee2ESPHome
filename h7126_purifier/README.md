# Govee H7126 Mini Purifier

The `govee_h7126` component controls the stock mini purifier controller, including fan modes, display sleep and filter life.

Connect the controller to an ESPHome [UART bus](https://esphome.io/components/uart/) at **19200 baud, 8N1**.
The example uses PA14 for TX and PA13 for RX.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: h7126_purifier/components
    components: [govee_h7126]

uart:
  tx_pin: PA14
  rx_pin: PA13
  baud_rate: 19200

binary_sensor:
  - platform: status
    id: govee_node_status
    internal: true

govee_h7126:
  status_id: govee_node_status
  update_interval: 10s

fan:
  - platform: govee_h7126
    id: purifier
    name: Purifier
    restore_mode: RESTORE_DEFAULT_ON
```

## Component

### Configuration variables

- **id** (*Optional*, ID): ID of this component, for use in lambdas and actions.
- **status_id** (*Required*, ID): [ESPHome Status](https://esphome.io/components/binary_sensor/status/)
  binary sensor.
  Drives the Wi-Fi icon. The driver takes Display Sleep and temporary wake into
  account and restores the icon after an MCU reconnect.
- **uart_id** (*Optional*, ID): The UART bus to use. Required when more than one
  UART bus is configured.
- **update_interval** (*Optional*, time): Status polling interval. Defaults to `10s`.
  Allowed range: **1s–10s**, inclusive; `never` is not supported.

## Entity platforms

Add the platform examples you need to the starter YAML. Merge entries under
the same key, such as `binary_sensor`.
Entity platforms use `govee_h7126_id` (*Optional*, ID) to select their parent
component. Omit it when there is only one `govee_h7126` component. Each entity
accepts the standard options and actions of its native ESPHome platform.

Grouped platform entries also accept an optional **id** for YAML `!extend`
merging. This identifies the group, not the parent component or a child entity.

## Fan

Exactly one fan entity is required per component. It supports power and
**3 speed levels**, with presets **Sleep, Low and High**. Setting a speed selects
manual operation. The preset and speed are updated from controller reports.

### Configuration variables

- **govee_h7126_id** (*Optional*, ID): Parent component.
- **restore_mode** (*Optional*): Native fan restore mode. Defaults to `NO_RESTORE`,
  which follows the controller without imposing an ESPHome boot state. Restoration
  waits for controller feedback before sending the restored state.
- All other options from [Fan](https://esphome.io/components/fan/).

Speed `1` is Sleep, `2` is Low and `3` is High. The stock app's Custom schedule
mode is not exposed as a fourth speed or a preset.

## Sensor

```yaml
sensor:
  - platform: govee_h7126
    filter_life:
      name: Filter Life
```

### Configuration variables

- **filter_life** (*Optional*, sensor): Remaining filter life in percent.
  Defaults to the measurement state class.

Each nested entity accepts all options from the native
[sensor](https://esphome.io/components/sensor/) platform.

## Switch

```yaml
switch:
  - platform: govee_h7126
    display_sleep:
      name: Display Sleep
```

### Configuration variables

- **display_sleep** (*Optional*, switch): Enables display sleep when On.

Each nested entity accepts all options from the native
[switch](https://esphome.io/components/switch/) platform.

Display Sleep defaults to the configuration category and supports native
**restore_mode** (default `DISABLED`). With `DISABLED`,
ESPHome follows controller feedback. Other restore modes are applied after the
first valid controller status. The `inverted` option is not supported.

## Number

```yaml
number:
  - platform: govee_h7126
    shutdown_timer:
      name: Shutdown Timer
```

### Configuration variables

- **shutdown_timer** (*Optional*, number): Requested shutdown duration in minutes,
  from `0` to `1440`, step `1`; `0` cancels it. Configuration category. The controller
  acknowledges the duration; countdown readback has not been established.

Each nested entity accepts all options from the native
[number](https://esphome.io/components/number/) platform.

## Binary Sensor

```yaml
binary_sensor:
  - platform: govee_h7126
    connected:
      name: MCU Connected
    display_temporarily_awake:
      name: Display Temporarily Awake
    filter_warning:
      name: Filter Warning
    filter_expired:
      name: Filter Expired
    motor_fault:
      name: Motor Fault
```

### Configuration variables

- **connected** (*Optional*, binary sensor): Valid controller status, expiring
  after 30 seconds without a full report. Connectivity device class, diagnostic category.
- **display_temporarily_awake** (*Optional*, binary sensor): Temporary panel wake
  while display sleep is enabled; not overall display state.
- **filter_warning** (*Optional*, binary sensor): Low-life filter warning.
- **filter_expired** (*Optional*, binary sensor): Expired filter.
- **motor_fault** (*Optional*, binary sensor): Controller-reported motor fault.
  The last three use the problem device class and diagnostic category.

Each nested entity accepts all options from the native
[binary sensor](https://esphome.io/components/binary_sensor/) platform.

For a plain **Display** sensor, combine fan power with the sleep and wake
states in a template binary sensor. Show Display as On while the fan is On
and either Display Sleep is Off or Display Temporarily Awake is On.

## Text Sensor

```yaml
text_sensor:
  - platform: govee_h7126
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
  - platform: govee_h7126
    panel_interaction:
      name: Panel Interaction
```

### Configuration variables

- **panel_interaction** (*Optional*, event): Emits `interaction` for the
  controller's panel-interaction flag. Button device class, diagnostic category.

Each nested entity accepts all options from the native
[event](https://esphome.io/components/event/) platform.

## Actions

These actions can be used in ESPHome automations. **id** (*Optional*, ID) selects
the `govee_h7126` component; omit it when there is only one. Action values marked
*templatable* accept lambdas. Standard fan, switch and number actions operate
on the corresponding entity IDs.

### `govee_h7126.wifi_icon` action

Sends an explicit Wi-Fi icon command. For normal operation, the driver
updates the icon automatically from `status_id`.

- **mode** (*Required*, templatable): `"off"`, `connecting`, `connected`, `binding_started`, or `binding_stopped`.
  An enum lambda returns its numeric value: `0` Off, `1` Connecting, `2` Connected, `3` Binding Started, `4` Binding Stopped.
- **id** (*Optional*, ID): Parent component.

Binding commands enter or leave the controller's pairing indication. They can
change panel behavior; they are not general-purpose blink effects.

### `govee_h7126.reset_filter_life` action

Sends the controller's filter-life reset command. The updated percentage and
filter flags are read back from the controller.

```yaml
button:
  - platform: template
    name: Reset Filter Life
    on_press:
      - govee_h7126.reset_filter_life: {}
```

- **id** (*Optional*, ID): Parent component. No other options.

## References

- [H7126 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7126/UART.md)
