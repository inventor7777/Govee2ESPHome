import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import number
from . import CONF_HUB_ID, HUB_SCHEMA, ShutdownTimer

DEPENDENCIES = ["govee_h7126"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("shutdown_timer"): number.number_schema(ShutdownTimer, icon="mdi:timer-outline", unit_of_measurement="min", entity_category="config"),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    if "shutdown_timer" in config:
        entity = await number.new_number(config["shutdown_timer"], parent, min_value=0, max_value=1440, step=1)
        cg.add(parent.set_shutdown_timer(entity))
