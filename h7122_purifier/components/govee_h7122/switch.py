import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import switch
from . import CONF_HUB_ID, HUB_SCHEMA, PurifierSwitch

DEPENDENCIES = ["govee_h7122"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("child_lock"): switch.switch_schema(PurifierSwitch, entity_category="config", icon="mdi:lock", default_restore_mode="DISABLED", block_inverted=True),
    cv.Optional("display_sleep"): switch.switch_schema(PurifierSwitch, entity_category="config", icon="mdi:monitor-off", default_restore_mode="DISABLED", block_inverted=True),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    for key, command in (("child_lock", 0x05), ("display_sleep", 0x07)):
        if key in config:
            entity = await switch.new_switch(config[key], parent, command)
            cg.add(getattr(parent, "set_" + key)(entity))
