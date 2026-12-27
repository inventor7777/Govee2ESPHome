import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import switch
from . import CONF_HUB_ID, HUB_SCHEMA, DisplaySleep

DEPENDENCIES = ["govee_h7126"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("display_sleep"): switch.switch_schema(DisplaySleep, entity_category="config", icon="mdi:monitor-off", default_restore_mode="DISABLED", block_inverted=True),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    if "display_sleep" in config:
        entity = await switch.new_switch(config["display_sleep"], parent)
        cg.add(parent.set_display_sleep(entity))
