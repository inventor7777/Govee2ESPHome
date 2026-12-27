import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import switch
from . import GoveeH7111, CONF_HUB_ID, ns
DEPENDENCIES = ["govee_h7111"]
DisplaySleep = ns.class_("DisplaySleep", switch.Switch)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7111),
    cv.Optional("display_sleep"): switch.switch_schema(DisplaySleep, icon="mdi:monitor-off", entity_category="config", default_restore_mode="DISABLED", block_inverted=True),
})
async def to_code(config):
    hub = await cg.get_variable(config[CONF_HUB_ID])
    if "display_sleep" in config:
        var = await switch.new_switch(config["display_sleep"], hub)
        cg.add(hub.set_display_sleep(var))
