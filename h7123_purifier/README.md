# Govee H7123 Purifier

The `govee_h7123` component controls the stock purifier controller, with 15-level fan control, filter settings and a shutdown timer.

Connect the controller to an ESPHome [UART bus](https://esphome.io/components/uart/) at **9600 baud, 8N1**.
The example uses PA14 for TX and PA13 for RX.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: h7123_purifier/components
    components: [govee_h7123]

uart:
  tx_pin: PA14
  rx_pin: PA13
  baud_rate: 9600

binary_sensor:
  - platform: status
    id: govee_node_status
    internal: true

govee_h7123:
  status_id: govee_node_status
  update_interval: 10s
  auto_mode_output: !lambda |-
    switch (category) {
      case 0: return 4;  // Excellent: Sleep
      case 1: return 1;  // Good: Low
      case 2: return 2;  // Moderate: Medium
      case 3: return 3;  // Poor: High
      case 4: return 4;  // Preprocessing: Sleep
      default: return 0;
    }

fan:
  - platform: govee_h7123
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
- **auto_mode_output** (*Required*, lambda): Chooses the output while Auto is active.
  Receives `uint8_t category`: `0` Excellent, `1` Good, `2` Moderate, `3` Poor,
  `4` Preprocessing. Return `1` Low, `2` Medium, `3` High, `4` Sleep, or `0` to
  leave the output unchanged. Other return values are rejected. Repeated identical
  outputs are not resent. The callback runs only with fresh controller feedback
  while the fan is On in Auto.
- **update_interval** (*Optional*, time): Status polling interval. Defaults to `10s`.
  Allowed range: **1s–10s**, inclusive; `never` is not supported.

## Entity platforms

Add the platform examples you need to the starter YAML. Merge entries under
the same key, such as `binary_sensor`.
Entity platforms use `govee_h7123_id` (*Optional*, ID) to select their parent
component. Omit it when there is only one `govee_h7123` component. Each entity
accepts the standard options and actions of its native ESPHome platform.

Grouped platform entries also accept an optional **id** for YAML `!extend`
merging. This identifies the group, not the parent component or a child entity.

## Fan

Exactly one fan entity is required per component. It supports power and
**15 speed levels**, with presets **Low, Medium, High, Sleep and Auto**. Setting a speed selects
manual operation. The preset and speed are updated from controller reports.

### Configuration variables

- **govee_h7123_id** (*Optional*, ID): Parent component.
- **restore_mode** (*Optional*): Native fan restore mode. Defaults to `NO_RESTORE`,
  which follows the controller without imposing an ESPHome boot state. Restoration
  waits for controller feedback before sending the restored state.
- All other options from [Fan](https://esphome.io/components/fan/).

Auto policy is supplied by `auto_mode_output`. The callback does not change
the exposed Auto preset when it selects an underlying output.

## Sensor

```yaml
sensor:
  - platform: govee_h7123
    pm25:
      name: PM2.5
    filter_life:
      name: Filter Life
    filter_use_counter:
      name: Filter Use Counter
      filters:
        - round_to_multiple_of: 100
```

### Configuration variables

- **pm25** (*Optional*, sensor): PM2.5 concentration in µg/m³.
  Device class `pm25`, state class `measurement`.
- **filter_life** (*Optional*, sensor): Remaining filter life in percent.
  Defaults to the measurement state class.
- **filter_use_counter** (*Optional*, sensor): Controller's weighted filter-use
  counter. Diagnostic category, state class `total_increasing`, disabled by
  default (`disabled_by_default: true`). Queried every 60 seconds. The
  controller resets the counter when filter life is reset.

Each nested entity accepts all options from the native
[sensor](https://esphome.io/components/sensor/) platform.

## Number

```yaml
number:
  - platform: govee_h7123
    shutdown_timer:
      name: Shutdown Timer
    wear_coefficient_low:
      name: Filter Wear Coefficient Low
    wear_coefficient_medium:
      name: Filter Wear Coefficient Medium
    wear_coefficient_high:
      name: Filter Wear Coefficient High
    wear_coefficient_sleep:
      name: Filter Wear Coefficient Sleep
    wear_coefficient_auto:
      name: Filter Wear Coefficient Auto
    wear_coefficient_custom:
      name: Filter Wear Coefficient Custom
```

### Configuration variables

- **shutdown_timer** (*Optional*, number): Shutdown timer in minutes, from `0` to
  `1440`, step `1`. `0` cancels it. Controller readback updates the number as the
  timer counts down.
- **wear_coefficient_low**, **wear_coefficient_medium**, **wear_coefficient_high**,
  **wear_coefficient_sleep**, **wear_coefficient_auto**, **wear_coefficient_custom**
  (*Optional*, number): Controller-stored filter-wear coefficients, each from `0`
  to `250`, step `1`. These affect weighted filter use, not fan speed.

These numbers default to the configuration category. Configured wear
coefficients are refreshed every 60 seconds.

Each nested entity accepts all options from the native
[number](https://esphome.io/components/number/) platform.

## Switch

```yaml
switch:
  - platform: govee_h7123
    child_lock:
      name: Pet Lock
    display_sleep:
      name: Display Sleep
```

### Configuration variables

- **child_lock** (*Optional*, switch): Locks the panel controls.
- **display_sleep** (*Optional*, switch): Enables display sleep when On.

Each nested entity accepts all options from the native
[switch](https://esphome.io/components/switch/) platform.

Switches default to the configuration category and support native
**restore_mode** (default `DISABLED`). With `DISABLED`,
ESPHome follows controller feedback. Other restore modes are applied after the
first valid controller status. The `inverted` option is not supported.

## Binary Sensor

```yaml
binary_sensor:
  - platform: govee_h7123
    connected:
      name: MCU Connected
    display_temporarily_awake:
      name: Display Temporarily Awake
    filter_warning:
      name: Filter Warning
    filter_expired:
      name: Filter Expired
```

### Configuration variables

- **connected** (*Optional*, binary sensor): Valid controller status, expiring
  after 30 seconds without a full report. Connectivity device class, diagnostic category.
- **display_temporarily_awake** (*Optional*, binary sensor): The panel was
  temporarily woken while display sleep is enabled. This is not the overall
  display state. To derive that state in YAML, combine it with `not Display Sleep`.
- **filter_warning** (*Optional*, binary sensor): Low-life filter warning.
- **filter_expired** (*Optional*, binary sensor): Expired filter.
  Filter sensors use the problem device class and diagnostic category.

Each nested entity accepts all options from the native
[binary sensor](https://esphome.io/components/binary_sensor/) platform.

For a plain **Display** sensor, combine fan power with the sleep and wake
states in a template binary sensor. Show Display as On while the fan is On
and either Display Sleep is Off or Display Temporarily Awake is On.

## Text Sensor

```yaml
text_sensor:
  - platform: govee_h7123
    air_quality:
      name: Air Quality
    mcu_firmware_version:
      name: MCU Firmware Version
    mcu_hardware_version:
      name: MCU Hardware Version
```

### Configuration variables

- **air_quality** (*Optional*, text sensor): One of `Excellent`, `Good`, `Moderate`, `Poor`, `Preprocessing` or `Unknown`.
- **mcu_firmware_version** (*Optional*, text sensor): Firmware version reported by the controller.
- **mcu_hardware_version** (*Optional*, text sensor): Hardware version reported by the controller.

Each nested entity accepts all options from the native
[text sensor](https://esphome.io/components/text_sensor/) platform.

## Event

```yaml
event:
  - platform: govee_h7123
    panel_interaction:
      name: Panel Interaction
```

### Configuration variables

- **panel_interaction** (*Optional*, event): Emits `interaction` when a controller
  report has the panel-interaction flag. Uses the button device class and
  diagnostic category. This is an event, not an operation fault.

Each nested entity accepts all options from the native
[event](https://esphome.io/components/event/) platform.

## Actions

These actions can be used in ESPHome automations. **id** (*Optional*, ID) selects
the `govee_h7123` component; omit it when there is only one. Action values marked
*templatable* accept lambdas. Standard fan, switch and number actions operate
on the corresponding entity IDs.

### `govee_h7123.wifi_icon` action

Sends an explicit Wi-Fi icon command. For normal operation, the driver
updates the icon automatically from `status_id`.

- **mode** (*Required*, templatable): `"off"`, `connecting`, `connected`, `binding_started`, or `binding_stopped`.
  An enum lambda returns its numeric value: `0` Off, `1` Connecting, `2` Connected, `3` Binding Started, `4` Binding Stopped.
- **id** (*Optional*, ID): Parent component.

Binding commands enter or leave the controller's pairing indication. They can
change panel behavior; they are not general-purpose blink effects.

### `govee_h7123.reset_filter_life` action

Resets the controller's filter life and weighted filter-use counter. It does
not change the six wear coefficients. To reset coefficients, use native
`number.set` actions with your desired defaults.

```yaml
button:
  - platform: template
    name: Reset Filter Life
    on_press:
      - govee_h7123.reset_filter_life: {}
```

- **id** (*Optional*, ID): Parent component. No other options.

## References

- [H7123 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7123/UART.md)
