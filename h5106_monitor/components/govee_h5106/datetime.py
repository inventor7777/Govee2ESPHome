import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import datetime
from esphome.const import CONF_ID
from . import GoveeH5106, CONF_GOVEE_H5106_ID, ns

DEPENDENCIES = ["govee_h5106"]
ProfileTime = ns.class_("ProfileTime", datetime.TimeEntity)
PROFILE_SCHEMA = cv.Schema({
    cv.Optional("start"): datetime.time_schema(ProfileTime).extend({cv.Optional("entity_category", default="config"): cv.entity_category}),
    cv.Optional("end"): datetime.time_schema(ProfileTime).extend({cv.Optional("entity_category", default="config"): cv.entity_category}),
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
        for time_index, time_key in enumerate(("start", "end")):
            if time_key in profile:
                entity = await datetime.new_datetime(profile[time_key], var, offset + time_index * 2)
                cg.add(var.set_profile_time(profile_index * 2 + time_index, entity))
