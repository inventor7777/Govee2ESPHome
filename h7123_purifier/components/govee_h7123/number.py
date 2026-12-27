import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]
ShutdownTimer = ns.class_("ShutdownTimer", number.Number)
WearCoefficient = ns.class_("WearCoefficient", number.Number)
WEAR_MODES = ("low", "medium", "high", "sleep", "auto", "custom")
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
    cv.Optional("shutdown_timer"): number.number_schema(ShutdownTimer, entity_category="config", icon="mdi:timer-outline", unit_of_measurement="min"),
    cv.Optional("wear_coefficient_low"): number.number_schema(WearCoefficient, entity_category="config", icon="mdi:filter-cog"),
    cv.Optional("wear_coefficient_medium"): number.number_schema(WearCoefficient, entity_category="config", icon="mdi:filter-cog"),
    cv.Optional("wear_coefficient_high"): number.number_schema(WearCoefficient, entity_category="config", icon="mdi:filter-cog"),
    cv.Optional("wear_coefficient_sleep"): number.number_schema(WearCoefficient, entity_category="config", icon="mdi:filter-cog"),
    cv.Optional("wear_coefficient_auto"): number.number_schema(WearCoefficient, entity_category="config", icon="mdi:filter-cog"),
    cv.Optional("wear_coefficient_custom"): number.number_schema(WearCoefficient, entity_category="config", icon="mdi:filter-cog"),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    for selector, mode in enumerate(WEAR_MODES, 1):
        key = "wear_coefficient_" + mode
        if key in config:
            entity = await number.new_number(config[key], var, selector, min_value=0, max_value=250, step=1)
            cg.add(var.set_wear_coefficient(selector, entity))
    if "shutdown_timer" in config:
        entity = await number.new_number(config["shutdown_timer"], var, min_value=0, max_value=1440, step=1)
        cg.add(var.set_shutdown_timer(entity))
