# Govee H7131 / H7134 Heater

The `govee_heater` component controls the stock H7131 and H7134 heater controllers. It exposes a climate entity that synchronizes with the panel, using a native ESPHome thermostat for timing and hysteresis.

Connect the controller to an ESPHome [UART bus](https://esphome.io/components/uart/) at **9600 baud, 8N1**.
The example uses PA14 for TX and PA13 for RX.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: heater/components
    components: [govee_heater]

uart:
  tx_pin: PA14
  rx_pin: PA13
  baud_rate: 9600

binary_sensor:
  - platform: status
    id: govee_node_status
    internal: true

govee_heater:
  status_id: govee_node_status
  update_interval: 5s
  id: heater
  model: H7134
```

Add the [climate example](#climate) to configure the internal thermostat and
the climate entity exposed to Home Assistant.

## Component

### Configuration variables

- **id** (*Optional*, ID): ID of this component, for use in lambdas and actions.
- **status_id** (*Required*, ID): [ESPHome Status](https://esphome.io/components/binary_sensor/status/)
  binary sensor.
  Drives the Wi-Fi icon. The driver follows each model’s panel feedback and
  restores the icon after an MCU reconnect.
- **uart_id** (*Optional*, ID): The UART bus to use. Required when more than one
  UART bus is configured.
- **model** (*Required*): `H7131` or `H7134`. Unsupported model-specific entities
  are rejected during validation.
- **update_interval** (*Optional*, time): Status polling interval. Defaults to `5s`.
  Allowed range: **1s–10s**, inclusive; `never` is not supported.

## AutoReflect

Use `control_temperature` as the thermostat sensor, as shown in the
[climate example](#climate). The climate entity also shows this value as its
current temperature. Both use a fresh AutoReflect reading when available and
fall back to the onboard sensor.

With the [shared AutoReflect package](../README.md#autoreflect-package), enter
the source in **AutoReflect Sensor Entity ID** on the Home Assistant device
page. **AutoReflect Sensor Unit** detects the unit or lets you override it.
Clearing the field returns the thermostat to the onboard sensor.

You can also supply a Celsius reading from an ESPHome automation:

```yaml
on_value:
  - govee_heater.auto_reflect:
      temperature_c: !lambda return x;
```

Valid readings from −10 to 45 °C renew the five-minute timeout, including
unchanged readings. An invalid reading or timeout restores the onboard
sensor. **AutoReflect Active** reports that the external reading is available.
The H7134 also sends the external reading to its controller.

## Polling

Controller status expires after 15 seconds. Choose a shorter polling interval
if you want time for another poll before a missed reply triggers a timeout.

## Entity platforms

Add the platform examples you need to the starter YAML. Merge entries under
the same key, such as `binary_sensor`.
Entity platforms use `govee_heater_id` (*Optional*, ID) to select their parent
component. Omit it when there is only one `govee_heater` component. Each entity
accepts the standard options and actions of its native ESPHome platform.

Grouped platform entries also accept an optional **id** for YAML `!extend`
merging. This identifies the group, not the parent component or a child entity.

Use one platform group per domain for each heater component.

## Climate

The visible climate entity supports native Off, Heat/Cool, Fan Only and Heat on
both models. Heat runs the selected Low, Medium or High level directly. Heat/Cool
uses the lower setpoint for heat, idles between setpoints, and runs the blower
above the upper setpoint. The blower is reported as Fan. Fan Only runs the
blower directly. Oscillation uses the native climate swing control.

In Heat/Cool, fixed fan settings choose the heat level when the thermostat calls
for heat. Auto fan selects staged heating through `auto_mode_output`. The upper
setpoint requests fan-only circulation independently of the selected heating
level. Selecting Auto fan in Heat republishes the current fixed selection.

Setpoints are 5–30°C with a minimum 1°C separation. They default to 20°C for
heating and 25°C for the fan. Both setpoints are restored on boot. The H7134
panel changes the lower target and can raise the upper target to preserve the
1°C separation.

Use `climate.set_hvac_mode` with `heat_cool` for automations that selected the
former Auto mode or preset. Automations changing both temperatures use
`target_temp_low` and `target_temp_high`.

The internal thermostat handles deadband and minimum run/off times. The
heater component applies its heat, blower and idle requests and synchronizes
external power changes and faults with both climates. Keep the thermostat
engine internal to expose a single climate entity to Home Assistant.

```yaml
sensor:
  - platform: govee_heater
    control_temperature:
      id: heater_control_temperature
      internal: true

climate:
  - platform: thermostat
    id: heater_thermostat
    internal: true
    name: Thermostat Engine
    sensor: heater_control_temperature
    visual:
      min_temperature: 5
      max_temperature: 30
      temperature_step: 1
    heat_deadband: 0.5
    heat_overrun: 0.0
    min_heating_off_time: 30s
    min_heating_run_time: 30s
    cool_deadband: 0.5
    cool_overrun: 0.0
    min_cooling_off_time: 30s
    min_cooling_run_time: 30s
    set_point_minimum_differential: 1
    min_idle_time: 30s
    startup_delay: true
    on_boot_restore_from: memory
    default_preset: Home
    preset:
      - name: Home
        default_target_temperature_low: 20
        default_target_temperature_high: 25
        mode: 'OFF'
    heat_action:
      - lambda: id(heater).thermostat_heat();
    cool_action:
      - lambda: id(heater).thermostat_fan();
    heat_cool_mode: true
    idle_action:
      - lambda: id(heater).thermostat_stop();
    off_mode:
      - lambda: id(heater).thermostat_stop();

  - platform: govee_heater
    id: heater_climate
    name: None
    thermostat_id: heater_thermostat
    auto_mode_output: !lambda |-
      if (!heating) return 0;
      const float gap = target - current;
      if (gap > 3.0f) return 3;
      if (gap > 1.0f) return 2;
      return 1;
```

### Configuration variables

- **govee_heater_id** (*Optional*, ID): Parent component.
- **thermostat_id** (*Required*, ID): Native thermostat climate used as the internal
  controller. Configure its sensor, hysteresis, timing and actions separately.
  Its internal cooling action requests the blower.
- **auto_mode_output** (*Required*, lambda): Receives `bool heating`, `float target`
  and `float current` (temperatures in °C). This callback selects a heat stage when the
  HVAC mode is Heat/Cool and the fan mode is Auto. When `heating` is true, return `1` Low,
  `2` Medium or `3` High. Other values inhibit heating. When false, the callback
  can reset any policy state; its return value is ignored.
- **visual** (*Optional*, mapping): Native climate display limits. Defaults to
  5–30°C with a 1°C step.
- All other options from [Climate](https://esphome.io/components/climate/).

Use the native [Thermostat](https://esphome.io/components/climate/thermostat/)
options for heating timings. The output lambda can read YAML settings such as
an Auto Temperature Response select. The component reevaluates it every second
and holds each heat stage for at least 30 seconds during continuous heating.
The hold applies to changes between heat stages. To add stage hysteresis, read
`id(heater_climate).auto_heat_level()` for the current Auto heat stage or `0`
between calls for heat.

Climate state is restored from ESPHome memory after fresh controller feedback.
H7134 panel setpoint changes synchronize back to ESPHome; H7131 has no local
setpoint adjustment, so ESPHome supplies its Auto setpoint. A controller fault,
invalid required temperature or loss of controller status inhibits the relevant
output; shutdown does not repeatedly restart the controller's cooldown sequence.

## Sensor

```yaml
sensor:
  - platform: govee_heater
    cutoff_remaining:
      name: Automatic Cutoff Remaining
    warnings_raw:
      name: Warnings Raw
```

### Configuration variables

- **temperature** (*Optional*, sensor): Onboard temperature in °C, temperature
  device class and measurement state class.
- **control_temperature** (*Optional*, sensor): Temperature used by the
  thermostat in °C. Defaults to the temperature device class and measurement
  state class. Set `internal: true` to use it only within ESPHome.
- **cutoff_remaining** (*Optional*, sensor): Minutes until the controller's
  automatic 24-hour cutoff. Duration device class and measurement state class;
  this is not lifetime runtime.
- **warnings_raw** (*Optional*, sensor): Controller warning and source flags,
  including unmapped bits. Diagnostic category.
  Model-specific panel flags are not necessarily faults.

Each nested entity accepts all options from the native
[sensor](https://esphome.io/components/sensor/) platform.

## Binary Sensor

```yaml
binary_sensor:
  - platform: govee_heater
    connected:
      name: MCU Connected
    auto_reflect_active:
      name: AutoReflect Active
    appliance_running:
      name: Running
    fault:
      name: Fault
    overheat:
      name: Overheat
    tip_over:
      name: Tip Over
    sensor_fault:
      name: Temperature Sensor Fault
    auto_shutdown:
      name: Automatic Shutdown
```

### Configuration variables

- **connected** (*Optional*, binary sensor): Valid controller feedback.
  Connectivity device class and diagnostic category; status expires after 15 seconds.
- **appliance_running** (*Optional*, binary sensor): Controller-reported appliance
  operation. Running device class, diagnostic category.
- **fault** (*Optional*, binary sensor): Aggregate control-inhibited/fault indication.
- **overheat** (*Optional*, binary sensor): Controller overheat fault.
- **tip_over** (*Optional*, binary sensor): Controller tip-over fault.
- **sensor_fault** (*Optional*, binary sensor): Invalid controller temperature sensor.
- **auto_shutdown** (*Optional*, binary sensor): Controller automatic shutdown flag.
  The 24-hour cutoff allows a fresh power-on request while the flag is set.
  A saved heating mode is restored as OFF if the controller reports the cutoff at boot.
  Fault entities use the problem device class and diagnostic category.
- **display_visible** (*Optional*, binary sensor, **H7134 only**): Actual display
  visibility reported by the controller.
- **display_temporarily_awake** (*Optional*, binary sensor, **H7131 only**): Panel
  temporarily woken during display sleep. A **Display** template can combine
  `appliance_running` with `not Display Sleep or Display Temporarily Awake`.

Each nested entity accepts all options from the native
[binary sensor](https://esphome.io/components/binary_sensor/) platform.

## Switch

```yaml
switch:
  - platform: govee_heater
    child_lock:
      name: Child Lock
    display_sleep:
      name: Display Sleep
```

### Configuration variables

- **child_lock** (*Optional*, switch): Panel lock.
  Native restore modes supported; defaults to `DISABLED`.
- **display_sleep** (*Optional*, switch): Enables display sleep when On.
  Native restore modes supported; defaults to
  `RESTORE_DEFAULT_OFF`.
- **display_auto_off** (*Optional*, switch): Alias for `display_sleep`; configure
  only one of the two names.

These switches default to the configuration category.
Restore writes wait for valid controller feedback. Switch inversion is not supported.

Each nested entity accepts all options from the native
[switch](https://esphome.io/components/switch/) platform.

## Number

```yaml
number:
  - platform: govee_heater
    shutdown_timer:
      name: Shutdown Timer
```

### Configuration variables

- **shutdown_timer** (*Optional*, number): Shutdown countdown in minutes.
  Range `0`–`1440`; step `1` on H7131, `60` on H7134. Setting `0` cancels it.
  Controller reports update the number as the timer counts down. Defaults to
  the configuration category.

Each nested entity accepts all options from the native
[number](https://esphome.io/components/number/) platform.

## Text Sensor

```yaml
text_sensor:
  - platform: govee_heater
    mcu_firmware_version:
      name: MCU Firmware Version
```

### Configuration variables

- **mcu_firmware_version** (*Optional*, text sensor): Firmware version reported by the controller.

Each nested entity accepts all options from the native
[text sensor](https://esphome.io/components/text_sensor/) platform.

## Event

```yaml
event:
  - platform: govee_heater
    light_button:
      name: Light Button
```

### Configuration variables

- **light_button** (*Optional*, event): H7131 emits `toggle`; H7134 emits
  `turn_on`, `turn_off` or `toggle`. These events do not control a light directly.
  Use native light actions in YAML to implement the desired button behavior.
- **panel_interaction** (*Optional*, event, **H7131 only**): Emits `interaction`
  for controller-reported panel changes. Not an operation fault.

Each nested entity accepts all options from the native
[event](https://esphome.io/components/event/) platform.

## Actions

These actions can be used in ESPHome automations. **id** (*Optional*, ID) selects
the `govee_heater` component; omit it when there is only one. Action values marked
*templatable* accept lambdas. Standard fan, switch and number actions operate
on the corresponding entity IDs.

### `govee_heater.wifi_icon` action

Sends an explicit Wi-Fi icon command. For normal operation, the driver
updates the icon automatically from `status_id`.

- **mode** (*Required*, templatable): `"off"`, `connecting`, `connected`, `binding_started`, or `binding_stopped`.
  An enum lambda returns its numeric value: `0` Off, `1` Connecting, `2` Connected, `3` Binding Started, `4` Binding Stopped.
- **id** (*Optional*, ID): Parent component.

Binding commands enter or leave the controller's pairing indication. They can
change panel behavior; they are not general-purpose blink effects.

## References

- [H7131 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7131/UART.md)
- [H7134 UART reference](https://github.com/inventor7777/Govee-Reverse-Engineering/blob/main/H7134/UART.md)
