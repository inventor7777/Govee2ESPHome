# Govee ESPHome components

Control Govee appliances locally through ESPHome. These components keep the
stock appliance controller in place and replace the Wi-Fi module's firmware.
GPIO-only devices such as the smart plugs and H601F downlight use other ESPHome
configurations. For board wiring, backups and UART protocol details, see the
[Govee reverse-engineering workbench](https://github.com/inventor7777/Govee-Reverse-Engineering).

## Install in ESPHome

Once a component is published, add its GitHub source to your device YAML.
This example loads the H5106 monitor.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/Govee2ESPHome
      path: h5106_monitor/components
    components: [govee_h5106]
```

Copy the starter YAML from the guide for your model. Add its entity options
to the matching platform entries. Pin `ref:` under `source:` to stay on a
specific version.
See the [ESPHome external components reference](https://esphome.io/components/external_components/).

> [!WARNING]
> I use these components personally, and am providing them here so others can use them. However, I may update the syntax at any time, so existing configurations may break. I'd recommend pinning a version that works until you decide you want to update.

## Status and display

For components that require `status_id`, pass an internal ESPHome
[Status binary sensor](https://esphome.io/components/binary_sensor/status/).
The driver updates the network indication automatically. You can use any
binary sensor you wish, but the built in Status sensor has the least configuration.

**Display Sleep** is the saved panel setting. Where controller feedback
supports it, the device can expose a **Display** binary sensor using direct
feedback or power, sleep, and temporary-wake inputs. The H7122 and H5106
guides describe the screen settings available on those models.

## AutoReflect

The shared AutoReflect package supports the H7111 fan and both heaters. Add
it under `packages:` and set `auto_reflect_hub_id` to your component's hub ID.
For an H7111 with `id: fan_hub`:

```yaml
packages:
  govee_auto_reflect:
    url: https://github.com/inventor7777/Govee2ESPHome
    ref: main
    files:
      - path: govee-auto-reflect.yaml
        vars:
          auto_reflect_hub_id: fan_hub
          auto_reflect_source_id: fan_room_temperature
```

For a heater, set `auto_reflect_hub_id: heater` and
`auto_reflect_source_id: heater_room_temperature` in the same include.

On the Home Assistant device page, enter a temperature sensor's entity ID
in **AutoReflect Sensor Entity ID**. Leave **AutoReflect Sensor Unit** on
**Auto** to read the sensor's reported °C, °F, or K. Select **Celsius** or
**Fahrenheit** to override it. The device saves the ID and clears AutoReflect
when the field is blank. The package uses a linked wizard input to update
the subscription when the ID changes on the device page.
