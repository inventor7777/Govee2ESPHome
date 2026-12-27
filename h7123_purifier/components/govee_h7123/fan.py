import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import fan
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]
PurifierFan = ns.class_("PurifierFan", fan.Fan)
CONFIG_SCHEMA = fan.fan_schema(PurifierFan, default_restore_mode="NO_RESTORE").extend({
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    entity = cg.new_Pvariable(config[CONF_ID], var)
    await fan.register_fan(entity, config)
    cg.add(entity.set_supported_preset_modes(["Low", "Medium", "High", "Sleep", "Auto"]))
    cg.add(var.set_fan(entity))
