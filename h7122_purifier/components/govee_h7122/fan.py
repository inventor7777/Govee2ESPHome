import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import fan
from esphome.const import CONF_ID
from . import CONF_HUB_ID, HUB_SCHEMA, PurifierFan

DEPENDENCIES = ["govee_h7122"]

CONFIG_SCHEMA = fan.fan_schema(PurifierFan, default_restore_mode="NO_RESTORE").extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    var = cg.new_Pvariable(config[CONF_ID], parent)
    await fan.register_fan(var, config)
    cg.add(var.set_supported_preset_modes(["Low", "Medium", "High", "Sleep", "Auto"]))
    cg.add(parent.set_fan(var))
