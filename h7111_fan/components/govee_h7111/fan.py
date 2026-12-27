import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import fan
from esphome.const import CONF_ID
from . import GoveeH7111, CONF_HUB_ID, ns
DEPENDENCIES = ["govee_h7111"]
TowerFan = ns.class_("TowerFan", fan.Fan)
CONFIG_SCHEMA = fan.fan_schema(TowerFan, default_restore_mode="NO_RESTORE").extend({
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7111),
})
async def to_code(config):
    hub = await cg.get_variable(config[CONF_HUB_ID])
    var = cg.new_Pvariable(config[CONF_ID], hub)
    await fan.register_fan(var, config)
    cg.add(var.set_supported_preset_modes(["Nature", "Sleep", "Turbo", "Custom", "Auto"]))
    cg.add(hub.set_fan(var))
