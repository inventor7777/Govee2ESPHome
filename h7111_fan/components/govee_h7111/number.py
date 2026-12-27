import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import number
from . import GoveeH7111, CONF_HUB_ID, ns
DEPENDENCIES = ["govee_h7111"]
ShutdownTimer = ns.class_("ShutdownTimer", number.Number)
AutoTemperature = ns.class_("AutoTemperature", number.Number)
AUTO_TEMPERATURES = ("auto_start_temperature", "auto_full_speed_temperature")
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7111),
    **{cv.Optional(key): number.number_schema(
        AutoTemperature, unit_of_measurement="°C", device_class="temperature", entity_category="config",
    ) for key in AUTO_TEMPERATURES},
    cv.Optional("shutdown_timer"): number.number_schema(ShutdownTimer, icon="mdi:timer-outline", unit_of_measurement="min", entity_category="config"),
})
async def to_code(config):
    hub = await cg.get_variable(config[CONF_HUB_ID])
    if "shutdown_timer" in config:
        var = await number.new_number(config["shutdown_timer"], hub, min_value=0,max_value=1440,step=1)
        cg.add(hub.set_shutdown_timer(var))
    for key in AUTO_TEMPERATURES:
        if key in config:
            full_speed = key == "auto_full_speed_temperature"
            var = await number.new_number(config[key], hub, full_speed, min_value=10, max_value=40, step=0.5)
            cg.add(hub.set_auto_temperature_number(var, full_speed))
