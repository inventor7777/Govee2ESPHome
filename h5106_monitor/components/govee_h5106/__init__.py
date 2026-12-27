from esphome import automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, uart, time
from esphome.const import CONF_ID, CONF_TIME_ID, CONF_UPDATE_INTERVAL

DEPENDENCIES = ["uart"]
# The existing C++ hub declares optional entity classes and includes their headers.
AUTO_LOAD = ['sensor', 'binary_sensor', 'time', 'number', 'switch', 'datetime']
CONF_GOVEE_H5106_ID = "govee_h5106_id"
ns = cg.esphome_ns.namespace("govee_h5106")
GoveeH5106 = ns.class_("GoveeH5106", cg.PollingComponent, uart.UARTDevice)
def validate_update_interval(value):
    value = cv.positive_time_period_milliseconds(value)
    if not 1000 <= value.total_milliseconds <= 10000:
        raise cv.Invalid("update_interval must be between 1s and 10s")
    return value

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(GoveeH5106),
    cv.Required("status_id"): cv.use_id(binary_sensor.BinarySensor),
    cv.Optional(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
}).extend(cv.polling_component_schema("10s")).extend({
    cv.Optional(CONF_UPDATE_INTERVAL, default="10s"): validate_update_interval,
}).extend(uart.UART_DEVICE_SCHEMA)
FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "govee_h5106", baud_rate=115200, require_tx=True, require_rx=True,
    data_bits=8, parity="NONE", stop_bits=1,
)

async def to_code(config):
    cg.add_build_flag("-DPIN_SERIAL0_TX=14")
    cg.add_build_flag("-DPIN_SERIAL0_RX=13")
    # LibreTiny UART does not apply ESPHome rx_buffer_size to its fixed ring buffer.
    cg.add_build_flag("-DLT_SERIAL_BUFFER_SIZE=4096")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_status_id(await cg.get_variable(config["status_id"])))
    if CONF_TIME_ID in config:
        clock = await cg.get_variable(config[CONF_TIME_ID])
        cg.add(var.set_time_id(clock))


WifiIconAction = ns.class_("WifiIconAction", automation.Action)

@automation.register_action(
    "govee_h5106.wifi_icon", WifiIconAction,
    cv.Schema({
        cv.GenerateID(): cv.use_id(GoveeH5106),
        cv.Required("mode"): cv.templatable(cv.enum({'off': 0, 'connecting': 1, 'connected': 2}, lower=True)),
    }),
    synchronous=True,
)
async def wifi_icon_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    mode = await cg.templatable(config["mode"], args, cg.uint8)
    cg.add(var.set_mode(mode))
    return var


DisplaySettingAction = ns.class_("DisplaySettingAction", automation.Action)

def register_display_setting_action(name, command, key, options):
    @automation.register_action(
        "govee_h5106." + name, DisplaySettingAction,
        cv.Schema({
            cv.GenerateID(): cv.use_id(GoveeH5106),
            cv.Required(key): cv.templatable(cv.enum(options, lower=True)),
        }),
        synchronous=True,
    )
    async def to_code(config, action_id, template_arg, args):
        parent = await cg.get_variable(config[CONF_ID])
        var = cg.new_Pvariable(action_id, template_arg, parent, command)
        value = await cg.templatable(config[key], args, cg.uint8)
        cg.add(var.set_value(value))
        return var

register_display_setting_action("set_temperature_unit", 0x02, "unit", {"celsius": 0, "fahrenheit": 1})
register_display_setting_action("set_time_format", 0x17, "format", {"12h": 0, "24h": 1})
register_display_setting_action("set_screen_mode", 0x12, "mode", {"pm25": 0, "time": 1})
