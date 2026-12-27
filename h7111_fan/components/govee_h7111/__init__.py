from esphome import automation
import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import binary_sensor, uart
from esphome.const import CONF_ID, CONF_PLATFORM, CONF_UPDATE_INTERVAL

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["fan", "switch", "number", "binary_sensor", "text_sensor", "event"]
CONF_HUB_ID = "govee_h7111_id"
ns = cg.esphome_ns.namespace("govee_h7111")
GoveeH7111 = ns.class_("GoveeH7111", cg.PollingComponent, uart.UARTDevice)
def validate_update_interval(value):
    value = cv.positive_time_period_milliseconds(value)
    if not 1000 <= value.total_milliseconds <= 10000:
        raise cv.Invalid("update_interval must be between 1s and 10s")
    return value

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(GoveeH7111),
    cv.Required("status_id"): cv.use_id(binary_sensor.BinarySensor),
    cv.Required("custom_output"): cv.returning_lambda,
}).extend(cv.polling_component_schema("5s")).extend({
    cv.Optional(CONF_UPDATE_INTERVAL, default="5s"): validate_update_interval,
}).extend(uart.UART_DEVICE_SCHEMA)

def validate_fan(config):
    fans = [f for f in fv.full_config.get().get("fan", [])
            if f.get(CONF_PLATFORM) == "govee_h7111" and f[CONF_HUB_ID].id == config[CONF_ID].id]
    if len(fans) != 1:
        raise cv.Invalid("Exactly one fan platform: govee_h7111 is required per hub")
    return config

FINAL_VALIDATE_SCHEMA = cv.All(
    uart.final_validate_device_schema("govee_h7111", baud_rate=9600, require_tx=True,
                                     require_rx=True, data_bits=8, parity="NONE", stop_bits=1),
    validate_fan,
)
async def to_code(config):
    cg.add_build_flag("-DPIN_SERIAL0_TX=14")
    cg.add_build_flag("-DPIN_SERIAL0_RX=13")
    cg.add_build_flag("-DLT_SERIAL_BUFFER_SIZE=1024")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_status_id(await cg.get_variable(config["status_id"])))
    callback = await cg.process_lambda(config["custom_output"], [(cg.uint32, "elapsed_seconds")], return_type=cg.int_)
    cg.add(var.set_custom_output(callback))

AutoReflectAction = ns.class_("AutoReflectAction", automation.Action)

@automation.register_action("govee_h7111.auto_reflect", AutoReflectAction, cv.Schema({
    cv.GenerateID(): cv.use_id(GoveeH7111),
    cv.Required("temperature_c"): cv.templatable(cv.float_),
}), synchronous=True)
async def auto_reflect_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    cg.add(var.set_temperature_c(await cg.templatable(config["temperature_c"], args, cg.float_)))
    return var

WifiIconAction = ns.class_("WifiIconAction", automation.Action)
@automation.register_action("govee_h7111.wifi_icon", WifiIconAction, cv.Schema({
    cv.GenerateID(): cv.use_id(GoveeH7111),
    cv.Required("mode"): cv.templatable(cv.enum({"off":0,"connecting":1,"connected":2,"binding_started":3,"binding_stopped":4}, lower=True)),
}), synchronous=True)
async def wifi_icon_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg, await cg.get_variable(config[CONF_ID]))
    cg.add(var.set_mode(await cg.templatable(config["mode"], args, cg.uint8)))
    return var

SetOutputAction = ns.class_("SetOutputAction", automation.Action)
@automation.register_action("govee_h7111.set_output", SetOutputAction, cv.Schema({
    cv.GenerateID(): cv.use_id(GoveeH7111),
    cv.Required("mode"): cv.templatable(cv.enum({"normal":1,"nature":2,"sleep":3,"turbo":4,"controlled":5}, lower=True)),
    cv.Optional("speed", default=1): cv.templatable(cv.int_range(min=1,max=8)),
}), synchronous=True)
async def output_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg, await cg.get_variable(config[CONF_ID]))
    for key in ("mode", "speed"):
        cg.add(getattr(var, "set_"+key)(await cg.templatable(config[key], args, cg.uint8)))
    return var

TestModeAction = ns.class_("TestModeAction", automation.Action)
@automation.register_action("govee_h7111.test_mode", TestModeAction, cv.Schema({
    cv.GenerateID(): cv.use_id(GoveeH7111),
    cv.Required("value"): cv.templatable(cv.int_range(min=0,max=255)),
}), synchronous=True)
async def test_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg, await cg.get_variable(config[CONF_ID]))
    cg.add(var.set_value(await cg.templatable(config["value"], args, cg.uint8)))
    return var
