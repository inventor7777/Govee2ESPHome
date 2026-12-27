from esphome import automation
import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import binary_sensor, uart, fan, switch
from esphome.const import CONF_ID, CONF_UPDATE_INTERVAL

DEPENDENCIES = ["uart"]
# The shared C++ header references these entity types even when not configured.
AUTO_LOAD = ["text_sensor", "fan", "switch", "sensor", "binary_sensor"]
DOMAIN = "govee_h7122"
CONF_HUB_ID = "govee_h7122_id"
ns = cg.esphome_ns.namespace("govee_h7122")
GoveeH7122 = ns.class_("GoveeH7122", cg.PollingComponent, uart.UARTDevice)
PurifierFan = ns.class_("PurifierFan", fan.Fan)
PurifierSwitch = ns.class_("PurifierSwitch", switch.Switch)

HUB_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7122),
})
def validate_update_interval(value):
    value = cv.positive_time_period_milliseconds(value)
    if not 1000 <= value.total_milliseconds <= 10000:
        raise cv.Invalid("update_interval must be between 1s and 10s")
    return value

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(GoveeH7122),
    cv.Required("status_id"): cv.use_id(binary_sensor.BinarySensor),
}).extend(cv.polling_component_schema("10s")).extend({
    cv.Optional(CONF_UPDATE_INTERVAL, default="10s"): validate_update_interval,
}).extend(uart.UART_DEVICE_SCHEMA)

def validate_fan(config):
    fans = [entry for entry in fv.full_config.get().get("fan", [])
            if entry.get("platform") == DOMAIN and entry.get(CONF_HUB_ID) == config[CONF_ID]]
    if len(fans) != 1:
        raise cv.Invalid("Exactly one fan platform must reference this " + DOMAIN + " hub")
    return config

FINAL_VALIDATE_SCHEMA = cv.All(
    uart.final_validate_device_schema(
        DOMAIN, baud_rate=9600, require_tx=True, require_rx=True,
        data_bits=8, parity="NONE", stop_bits=1,
    ),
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


WifiIconAction = ns.class_("WifiIconAction", automation.Action)

@automation.register_action(
    "govee_h7122.wifi_icon", WifiIconAction,
    cv.Schema({
        cv.GenerateID(): cv.use_id(GoveeH7122),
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


TimerAction = ns.class_("TimerAction", automation.Action)

def register_timer_action(name, enabled):
    @automation.register_action(
        "govee_h7122." + name, TimerAction,
        cv.Schema({cv.GenerateID(): cv.use_id(GoveeH7122)}),
        synchronous=True,
    )
    async def to_code(config, action_id, template_arg, args):
        parent = await cg.get_variable(config[CONF_ID])
        return cg.new_Pvariable(action_id, template_arg, parent, enabled)

register_timer_action("custom_timer_enable", True)
register_timer_action("timer_cancel", False)


ResetFilterLifeAction = ns.class_("ResetFilterLifeAction", automation.Action)

@automation.register_action(
    "govee_h7122.reset_filter_life", ResetFilterLifeAction,
    cv.Schema({cv.GenerateID(): cv.use_id(GoveeH7122)}),
    synchronous=True,
)
async def reset_filter_life_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    return cg.new_Pvariable(action_id, template_arg, parent)
