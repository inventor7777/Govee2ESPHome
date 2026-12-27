import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome.const import CONF_ID
from . import GoveeH5106, CONF_GOVEE_H5106_ID, ns

DEPENDENCIES = ["govee_h5106"]
ProfileSwitch = ns.class_("ProfileSwitch", switch.Switch)
PROFILE_SCHEMA = cv.Schema({
    cv.Optional("enabled"): switch.switch_schema(ProfileSwitch, entity_category="config", icon="mdi:monitor", default_restore_mode="DISABLED", block_inverted=True).extend({cv.Optional("restore_mode", default="DISABLED"): cv.enum({"DISABLED": switch.RESTORE_MODES["DISABLED"]}, upper=True)}),
})
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H5106_ID): cv.use_id(GoveeH5106),
    cv.Optional("day_profile"): PROFILE_SCHEMA,
    cv.Optional("night_profile"): PROFILE_SCHEMA,
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H5106_ID])
    for profile_index, key in enumerate(("day_profile", "night_profile")):
        if key not in config:
            continue
        profile = config[key]
        offset = profile_index * 6
        if "enabled" in profile:
            entity = await switch.new_switch(profile["enabled"], var, offset + 5)
            cg.add(var.set_profile_switch(profile_index, entity))
