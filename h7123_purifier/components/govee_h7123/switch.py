import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]
PurifierSwitch = ns.class_("PurifierSwitch", switch.Switch)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
    cv.Optional("child_lock"): switch.switch_schema(PurifierSwitch, entity_category="config", icon="mdi:lock", default_restore_mode="DISABLED", block_inverted=True),
    cv.Optional("display_sleep"): switch.switch_schema(PurifierSwitch, entity_category="config", icon="mdi:monitor-off", default_restore_mode="DISABLED", block_inverted=True),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    for key, command in (("child_lock", 0x05), ("display_sleep", 0x07)):
        if key in config:
            entity = await switch.new_switch(config[key], var, command)
            cg.add(getattr(var, "set_" + key)(entity))
