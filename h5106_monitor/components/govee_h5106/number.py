import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number
from esphome.const import CONF_ID
from . import GoveeH5106, CONF_GOVEE_H5106_ID, ns

DEPENDENCIES = ["govee_h5106"]
ProfileBrightness = ns.class_("ProfileBrightness", number.Number)
PROFILE_SCHEMA = cv.Schema({
    cv.Optional("brightness"): number.number_schema(ProfileBrightness, entity_category="config", icon="mdi:brightness-6"),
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
        if "brightness" in profile:
            entity = await number.new_number(profile["brightness"], var, offset + 4, min_value=1, max_value=7, step=1)
            cg.add(var.set_profile_brightness(profile_index, entity))
