# Govee H7122 Purifier

The `govee_h7122` component controls the stock purifier controller, including fan speeds, display sleep, child lock and panel timer status.

Connect the controller to an ESPHome [UART bus](https://esphome.io/components/uart/) at **9600 baud, 8N1**.
The example uses PA14 for TX and PA13 for RX.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: h7122_purifier/components
    components: [govee_h7122]

uart:
  tx_pin: PA14
  rx_pin: PA13
  baud_rate: 9600

binary_sensor:
  - platform: status
    id: govee_node_status
    internal: true

govee_h7122:
  status_id: govee_node_status
  update_interval: 10s

fan:
  - platform: govee_h7122
    id: purifier
    name: Purifier
    restore_mode: RESTORE_DEFAULT_ON
```

## Component

### Configuration variables

- **id** (*Optional*, ID): ID of this component, for use in lambdas and actions.
- **status_id** (*Required*, ID): [ESPHome Status](https://esphome.io/components/binary_sensor/status/)
  binary sensor.
  Drives the Wi-Fi icon. Display Sleep suppresses the icon. The driver restores
  the icon after an MCU reconnect.
- **uart_id** (*Optional*, ID): The UART bus to use. Required when more than one
  UART bus is configured.
- **update_interval** (*Optional*, time): Status polling interval. Defaults to `10s`.
  Allowed range: **1s–10s**, inclusive; `never` is not supported.

## Entity platforms

Add the platform examples you need to the starter YAML. Merge entries under
the same key, such as `binary_sensor`.
Entity platforms use `govee_h7122_id` (*Optional*, ID) to select their parent
component. Omit it when there is only one `govee_h7122` component. Each entity
accepts the standard options and actions of its native ESPHome platform.

Grouped platform entries also accept an optional **id** for YAML `!extend`
merging. This identifies the group, not the parent component or a child entity.

## Fan

Exactly one fan entity is required per component. It supports power and
**13 speed levels**, with presets **Low, Medium, High, Sleep and Auto**. Setting a speed selects
manual operation. The preset and speed are updated from controller reports.

### Configuration variables

- **govee_h7122_id** (*Optional*, ID): Parent component.
- **restore_mode** (*Optional*): Native fan restore mode. Defaults to `NO_RESTORE`,
  which follows the controller without imposing an ESPHome boot state. Restoration
  waits for controller feedback before sending the restored state.
- All other options from [Fan](https://esphome.io/components/fan/).

The speed slider uses the 13-level Custom mode. Auto operation is handled by
the appliance controller; no YAML Auto callback is required.

## Sensor

```yaml
sensor:
  - platform: govee_h7122
    pm25:
      name: PM2.5
```

### Configuration variables

- **pm25** (*Optional*, sensor): PM2.5 concentration in µg/m³, with device class
  `pm25` and state class `measurement`.

Each nested entity accepts all options from the native
[sensor](https://esphome.io/components/sensor/) platform.

## Switch

```yaml
switch:
  - platform: govee_h7122
    child_lock:
      name: Child Lock
    display_sleep:
      name: Display Sleep
```

### Configuration variables

- **child_lock** (*Optional*, switch): Locks the panel controls.
- **display_sleep** (*Optional*, switch): Enables display sleep when On.
  The controller reports the saved setting. A temporary button wake does not
  change that setting, so the component exposes it as a switch.

Each nested entity accepts all options from the native
[switch](https://esphome.io/components/switch/) platform.

Switches default to the configuration category and support native
**restore_mode** (default `DISABLED`). With `DISABLED`,
ESPHome follows controller feedback. Other restore modes are applied after the
first valid controller status. The `inverted` option is not supported.

## Binary Sensor

```yaml
binary_sensor:
  - platform: govee_h7122
    connected:
      name: MCU Connected
    filter_expired:
      name: Filter Expired
    filter_warning:
      name: Filter Warning
```

### Configuration variables

- **connected** (*Optional*, binary sensor): Valid controller status is available.
  Connectivity device class; diagnostic category. Turns Off after 30 seconds
  without a valid full status report.
- **filter_expired** (*Optional*, binary sensor): The controller reports an expired filter.
- **filter_warning** (*Optional*, binary sensor): The controller reports the low-life filter warning.
  Both filter sensors use the problem device class and diagnostic category.

Each nested entity accepts all options from the native
[binary sensor](https://esphome.io/components/binary_sensor/) platform.

## Text Sensor

```yaml
text_sensor:
  - platform: govee_h7122
    air_quality:
      name: Air Quality
    panel_timer:
      name: Selected Panel Timer
    mcu_firmware_version:
      name: MCU Firmware Version
    mcu_hardware_version:
      name: MCU Hardware Version
```

### Configuration variables

- **air_quality** (*Optional*, text sensor): One of `Excellent`, `Good`, `Moderate`, `Poor` or `Unknown`.
- **panel_timer** (*Optional*, text sensor): One of `Off`, `On`, `2H`, `4H`, `8H` or `Unknown`. `On` means a timer is enabled without a recognized panel duration. This is the selected panel setting, **not remaining time**.
- **mcu_firmware_version** (*Optional*, text sensor): Firmware version reported by the controller.
- **mcu_hardware_version** (*Optional*, text sensor): Hardware version reported by the controller.

Each nested entity accepts all options from the native
[text sensor](https://esphome.io/components/text_sensor/) platform.

## Actions

These actions can be used in ESPHome automations. **id** (*Optional*, ID) selects
the `govee_h7122` component; omit it when there is only one. Action values marked
*templatable* accept lambdas. Standard fan, switch and number actions operate
on the corresponding entity IDs.

### `govee_h7122.wifi_icon` action

Sends an explicit Wi-Fi icon command. For normal operation, the driver
updates the icon automatically from `status_id`.

- **mode** (*Required*, templatable): `"off"`, `connecting`, `connected`, `binding_started`, or `binding_stopped`.
  An enum lambda returns its numeric value: `0` Off, `1` Connecting, `2` Connected, `3` Binding Started, `4` Binding Stopped.
- **id** (*Optional*, ID): Parent component.

Binding commands enter or leave the controller's pairing indication. They can
change panel behavior; they are not general-purpose blink effects.

### `govee_h7122.custom_timer_enable` action

Enables the controller's custom timer indication. This does **not** set a
duration or arrange an automatic shutdown; any custom countdown belongs in YAML.

```yaml
button:
  - platform: template
    name: Custom Timer Enable
    on_press:
      - govee_h7122.custom_timer_enable: {}
```

- **id** (*Optional*, ID): Parent component. No other options.

### `govee_h7122.timer_cancel` action

Cancels the controller timer, including a timer selected on the panel, and
clears its indication.

```yaml
button:
  - platform: template
    name: Timer Cancel
    on_press:
      - govee_h7122.timer_cancel: {}
```

- **id** (*Optional*, ID): Parent component. No other options.

### `govee_h7122.reset_filter_life` action

Sends the controller's filter-life reset command. Filter warning and expired
status are then read from the controller; this model does not report a filter-life percentage.

```yaml
button:
  - platform: template
    name: Reset Filter Life
    on_press:
      - govee_h7122.reset_filter_life: {}
```

- **id** (*Optional*, ID): Parent component. No other options.

## References

- [H7122 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7122/UART.md)
