import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import number
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]

ShutdownTimer = ns.class_("ShutdownTimer", number.Number)

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    cv.Optional("shutdown_timer"): number.number_schema(ShutdownTimer, unit_of_measurement="min", entity_category="config", icon="mdi:timer-outline"),
})
FINAL_VALIDATE_SCHEMA = validate_platform("number")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    if "shutdown_timer" in config:
        entity = await number.new_number(config["shutdown_timer"], var, min_value=0, max_value=1440, step=60 if config["_model"] == "H7134" else 1)
        cg.add(var.set_shutdown_timer(entity))
