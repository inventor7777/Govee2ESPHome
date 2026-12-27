# Govee H5106 Air Quality Monitor

The `govee_h5106` component reads temperature, humidity and PM2.5 from the stock sensor/display controller and configures its day/night display profiles.

Connect the controller to an ESPHome [UART bus](https://esphome.io/components/uart/) at **115200 baud, 8N1**.
The example uses PA14 for TX and PA13 for RX.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: h5106_monitor/components
    components: [govee_h5106]

uart:
  tx_pin: PA14
  rx_pin: PA13
  baud_rate: 115200

time:
  - platform: sntp
    id: monitor_time

binary_sensor:
  - platform: status
    id: govee_node_status
    internal: true

govee_h5106:
  status_id: govee_node_status
  time_id: monitor_time

sensor:
  - platform: govee_h5106
    temperature:
      name: Temperature
    humidity:
      name: Humidity
    pm25:
      name: PM2.5
```

## Component

### Configuration variables

- **id** (*Optional*, ID): ID of this component, for use in lambdas and actions.
- **status_id** (*Required*, ID): [ESPHome Status](https://esphome.io/components/binary_sensor/status/)
  binary sensor.
  Drives the Wi-Fi icon. The driver refreshes it when connectivity changes, the
  MCU reconnects, or the MCU asks for it.
- **uart_id** (*Optional*, ID): The UART bus to use. Required when more than one
  UART bus is configured.
- **time_id** (*Optional*, ID): Native [ESPHome time source](https://esphome.io/components/time/).
  The monitor syncs when the MCU requests its calendar, when the time source
  synchronizes while the MCU is online, and when the MCU connects or reconnects.
- **update_interval** (*Optional*, time): Status polling interval. Defaults to `10s`.
  Allowed range: **1s–10s**, inclusive; `never` is not supported.

## Entity platforms

Add the platform examples you need to the starter YAML. Merge entries under
the same key, such as `binary_sensor`.
Entity platforms use `govee_h5106_id` (*Optional*, ID) to select their parent
component. Omit it when there is only one `govee_h5106` component. Each entity
accepts the standard options and actions of its native ESPHome platform.

Grouped platform entries also accept an optional **id** for YAML `!extend`
merging. This identifies the group, not the parent component or a child entity.

## Sensor

### Configuration variables

- **temperature** (*Optional*, sensor): Temperature in °C, two decimal places,
  temperature device class and measurement state class.
- **humidity** (*Optional*, sensor): Relative humidity in %, two decimal places,
  humidity device class and measurement state class.
- **pm25** (*Optional*, sensor): PM2.5 in µg/m³, no decimal places, `pm25` device
  class and measurement state class.

Unavailable or invalid controller readings are published as unavailable. The
sensor values do not change units when the display temperature unit is changed.

Each nested entity accepts all options from the native
[sensor](https://esphome.io/components/sensor/) platform.

## Binary Sensor

```yaml
binary_sensor:
  - platform: govee_h5106
    connected:
      name: MCU Connected
```

### Configuration variables

- **connected** (*Optional*, binary sensor): A valid full controller status has
  been received within 30 seconds. Connectivity device class, diagnostic category.
  A timeout also invalidates the measurement sensors.

Each nested entity accepts all options from the native
[binary sensor](https://esphome.io/components/binary_sensor/) platform.

## Display profiles

The controller stores and applies separate Day and Night profiles. Configure
only the controls you need under the platforms below. Profile edits require a
fresh, complete controller report so unrelated settings can be preserved.
Changes are published after controller confirmation. If confirmation times out,
the component requests fresh status rather than repeatedly rewriting settings.

Set the start time, end time, brightness, and enabled state for each profile.
Turn off both **Day Display** and **Night Display** to turn off the screen.
The profile entities report the saved settings. The controller has no mapped
feedback for whether the screen is lit or temporarily awake.

## Switch

```yaml
switch:
  - platform: govee_h5106
    day_profile:
      enabled:
        name: Day Display Enabled
    night_profile:
      enabled:
        name: Night Display Enabled
```

### Configuration variables

- **day_profile**, **night_profile** (*Optional*, mapping): Profile to configure.
  Each accepts **enabled** (*Optional*, switch): Enables that controller profile.
  Configuration category. Only `restore_mode: DISABLED` is supported; the
  controller owns persistence. `inverted` is not supported.

Each nested entity accepts all options from the native
[switch](https://esphome.io/components/switch/) platform.

## Number

```yaml
number:
  - platform: govee_h5106
    day_profile:
      brightness:
        name: Day Display Brightness
    night_profile:
      brightness:
        name: Night Display Brightness
```

### Configuration variables

- **day_profile**, **night_profile** (*Optional*, mapping): Profile to configure.
  Each accepts **brightness** (*Optional*, number): Integer display level `1`–`7`,
  step `1`, configuration category. These are levels, not percentages.

Each nested entity accepts all options from the native
[number](https://esphome.io/components/number/) platform.

## Datetime

```yaml
datetime:
  - platform: govee_h5106
    day_profile:
      start:
        name: Day Display Start
      end:
        name: Day Display End
    night_profile:
      start:
        name: Night Display Start
      end:
        name: Night Display End
```

### Configuration variables

- **day_profile**, **night_profile** (*Optional*, mapping): Profile to configure.
  Each accepts **start** and **end** (*Optional*, time entity): Profile boundary
  in the controller's local time. Minute precision; seconds must be `0`.
  Defaults to `entity_category: config`.

Each nested entity accepts all options from the native
[datetime](https://esphome.io/components/datetime/) platform.

## Actions

These actions can be used in ESPHome automations. **id** (*Optional*, ID) selects
the `govee_h5106` component; omit it when there is only one. Action values marked
*templatable* accept lambdas. Standard fan, switch and number actions operate
on the corresponding entity IDs.

### `govee_h5106.wifi_icon` action

Sends an explicit Wi-Fi icon command. For normal operation, the driver
updates the icon automatically from `status_id`.

- **mode** (*Required*, templatable): `"off"`, `connecting`, `connected`.
  An enum lambda returns its numeric value: `0` Off, `1` Connecting, `2` Connected.
- **id** (*Optional*, ID): Parent component.

### `govee_h5106.set_temperature_unit` action

Changes the display temperature unit; measurement sensors remain in °C. This setting is write-only: there is no selected-value feedback or
ESPHome restoration.

```yaml
button:
  - platform: template
    name: Set Temperature Unit
    on_press:
      - govee_h5106.set_temperature_unit:
          unit: fahrenheit
```

- **id** (*Optional*, ID): Parent component.
- **unit** (*Required*, templatable): `celsius` or `fahrenheit`. Enum lambdas return `0` for
  the first option or `1` for the second.

### `govee_h5106.set_time_format` action

Changes the display clock format. This setting is write-only: there is no selected-value feedback or
ESPHome restoration.

```yaml
button:
  - platform: template
    name: Set Time Format
    on_press:
      - govee_h5106.set_time_format:
          format: "24h"
```

- **id** (*Optional*, ID): Parent component.
- **format** (*Required*, templatable): `"12h"` or `"24h"`. Enum lambdas return `0` for
  the first option or `1` for the second.

### `govee_h5106.set_screen_mode` action

Selects PM2.5 or clock display. This setting is write-only: there is no selected-value feedback or
ESPHome restoration.

```yaml
button:
  - platform: template
    name: Set Screen Mode
    on_press:
      - govee_h5106.set_screen_mode:
          mode: time
```

- **id** (*Optional*, ID): Parent component.
- **mode** (*Required*, templatable): `pm25` or `time`. Enum lambdas return `0` for
  the first option or `1` for the second.

## References

- [H5106 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H5106/UART.md)
