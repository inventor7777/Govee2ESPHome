from esphome import automation
import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import binary_sensor, uart
from esphome.const import CONF_ID, CONF_UPDATE_INTERVAL

DEPENDENCIES = ["uart"]
# Headers declare optional entity types even when their platforms are omitted.
AUTO_LOAD = ["text_sensor", "switch", "sensor", "number", "binary_sensor", "climate", "event"]
ns = cg.esphome_ns.namespace("govee_heater")
Model = ns.enum("Model", is_class=True)
MODELS = {"H7131": Model.H7131, "H7134": Model.H7134}
GoveeHeater = ns.class_("GoveeHeater", cg.PollingComponent, uart.UARTDevice)
# None means the model cannot currently implement this option.
MODEL_FEATURES = {
    "H7131": {"display_visible": None, "display_temporarily_awake": True, "panel_interaction": True},
    "H7134": {"display_visible": True, "display_temporarily_awake": None, "panel_interaction": None},
}

def validate_model_options(config):
    for option, supported in MODEL_FEATURES[config["model"]].items():
        if option in config and supported is None:
            raise cv.Invalid(f"{option} is not implemented for {config['model']}", path=[option])
    for aliases in (("display_auto_off", "display_sleep"), ("display_visible", "display_temporarily_awake")):
        if all(key in config for key in aliases):
            raise cv.Invalid(f"Use only one of {aliases[0]} and {aliases[1]}", path=[aliases[1]])
    return config

CONF_GOVEE_HEATER_ID = "govee_heater_id"

def hub_config(config):
    full = fv.full_config.get()
    return full.get_config_for_path(full.get_path_for_id(config[CONF_GOVEE_HEATER_ID])[:-1])

def validate_platform(domain):
    def validate(config):
        matches = [entry for entry in fv.full_config.get().get(domain, [])
                   if entry.get("platform") == "govee_heater"
                   and str(entry.get(CONF_GOVEE_HEATER_ID)) == str(config[CONF_GOVEE_HEATER_ID])]
        if len(matches) > 1:
            raise cv.Invalid(f"Only one {domain} platform group is allowed per govee_heater hub")
        config["_model"] = hub_config(config)["model"]
        validate_model_options({"model": config["_model"], **config})
        return config
    return validate

def validate_update_interval(value):
    value = cv.positive_time_period_milliseconds(value)
    if not 1000 <= value.total_milliseconds <= 10000:
        raise cv.Invalid("update_interval must be between 1s and 10s")
    return value

CONFIG_SCHEMA = cv.Schema({
    cv.Required("model"): cv.enum(MODELS, upper=True),
    cv.GenerateID(): cv.declare_id(GoveeHeater),
    cv.Required("status_id"): cv.use_id(binary_sensor.BinarySensor),
}).extend(cv.polling_component_schema("5s")).extend({
    cv.Optional(CONF_UPDATE_INTERVAL, default="5s"): validate_update_interval,
}).extend(uart.UART_DEVICE_SCHEMA)
FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "govee_heater", baud_rate=9600, require_tx=True, require_rx=True, data_bits=8, parity="NONE", stop_bits=1,
)

async def to_code(config):
    cg.add_build_flag("-DPIN_SERIAL0_TX=14")
    cg.add_build_flag("-DPIN_SERIAL0_RX=13")
    # LibreTiny ignores UART rx_buffer_size; size the actual hardware RX ring.
    cg.add_build_flag("-DLT_SERIAL_BUFFER_SIZE=1024")
    var = cg.new_Pvariable(config[CONF_ID])
    cg.add(var.set_model(config["model"]))
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_status_id(await cg.get_variable(config["status_id"])))


WifiIconAction = ns.class_("WifiIconAction", automation.Action)

@automation.register_action(
    "govee_heater.wifi_icon", WifiIconAction,
    cv.Schema({
        cv.GenerateID(): cv.use_id(GoveeHeater),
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

AutoReflectAction = ns.class_("AutoReflectAction", automation.Action)


@automation.register_action(
    "govee_heater.auto_reflect", AutoReflectAction,
    cv.Schema({
        cv.GenerateID(): cv.use_id(GoveeHeater),
        cv.Required("temperature_c"): cv.templatable(cv.float_),
    }),
    synchronous=True,
)
async def auto_reflect_to_code(config, action_id, template_arg, args):
    parent = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, parent)
    temperature = await cg.templatable(config["temperature_c"], args, cg.float_)
    cg.add(var.set_temperature_c(temperature))
    return var
