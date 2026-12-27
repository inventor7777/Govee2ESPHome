from esphome import automation
import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import binary_sensor, uart
from esphome.const import CONF_ID, CONF_PLATFORM, CONF_UPDATE_INTERVAL

DEPENDENCIES = ["uart"]
# The existing C++ hub declares optional entity classes and includes their headers.
AUTO_LOAD = ['event', 'text_sensor', 'fan', 'switch', 'sensor', 'number', 'binary_sensor']
CONF_GOVEE_H7123_ID = "govee_h7123_id"
ns = cg.esphome_ns.namespace("govee_h7123")
GoveeH7123 = ns.class_("GoveeH7123", cg.PollingComponent, uart.UARTDevice)

def validate_update_interval(value):
    value = cv.positive_time_period_milliseconds(value)
    if not 1000 <= value.total_milliseconds <= 10000:
        raise cv.Invalid("update_interval must be between 1s and 10s")
    return value

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(GoveeH7123),
    cv.Required("status_id"): cv.use_id(binary_sensor.BinarySensor),
    cv.Required("auto_mode_output"): cv.returning_lambda,
}).extend(cv.polling_component_schema("10s")).extend({
    cv.Optional(CONF_UPDATE_INTERVAL, default="10s"): validate_update_interval,
}).extend(uart.UART_DEVICE_SCHEMA)

def validate_fan(config):
    fans = [entry for entry in fv.full_config.get().get("fan", [])
            if entry.get(CONF_PLATFORM) == "govee_h7123"
            and entry[CONF_GOVEE_H7123_ID].id == config[CONF_ID].id]
    if len(fans) != 1:
        raise cv.Invalid("Exactly one fan platform: govee_h7123 is required for this hub")
    return config

FINAL_VALIDATE_SCHEMA = cv.All(
    uart.final_validate_device_schema("govee_h7123", baud_rate=9600, require_tx=True,
                                     require_rx=True, data_bits=8, parity="NONE", stop_bits=1),
    validate_fan,
)

async def to_code(config):
    cg.add_build_flag("-DPIN_SERIAL0_TX=14")
    cg.add_build_flag("-DPIN_SERIAL0_RX=13")
    # LibreTiny ignores UART rx_buffer_size; size the actual hardware RX ring.
    cg.add_build_flag("-DLT_SERIAL_BUFFER_SIZE=1024")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_status_id(await cg.get_variable(config["status_id"])))
    output = await cg.process_lambda(config["auto_mode_output"], [(cg.uint8, "category")], return_type=cg.int_)
    cg.add(var.set_auto_mode_output(output))


WifiIconAction = ns.class_("WifiIconAction", automation.Action)

@automation.register_action(
    "govee_h7123.wifi_icon", WifiIconAction,
    cv.Schema({
        cv.GenerateID(): cv.use_id(GoveeH7123),
        cv.Required("mode"): cv.templatable(cv.enum({'off': 0, 'connecting': 1, 'connected': 2, 'binding_started': 3, 'binding_stopped': 4}, lower=True)),
    }),
    synchronous=True,
)
async def wifi_icon_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    mode = await cg.templatable(config["mode"], args, cg.uint8)
    cg.add(var.set_mode(mode))
    return var


ResetFilterLifeAction = ns.class_("ResetFilterLifeAction", automation.Action)

@automation.register_action(
    "govee_h7123.reset_filter_life", ResetFilterLifeAction,
    cv.Schema({cv.GenerateID(): cv.use_id(GoveeH7123)}),
    synchronous=True,
)
async def reset_filter_life_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    return cg.new_Pvariable(action_id, template_arg, parent)
