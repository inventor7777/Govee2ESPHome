import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import event
from . import GoveeH7111, CONF_HUB_ID
DEPENDENCIES = ["govee_h7111"]
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7111),
    cv.Optional("controller_event"): event.event_schema(),
})
async def to_code(config):
    hub = await cg.get_variable(config[CONF_HUB_ID])
    for key in ('controller_event',):
        if key in config:
            var = await event.new_event(config[key], event_types=["binding_started", "test_started", "test_advanced", "factory_reset"])
            cg.add(getattr(hub, "set_" + key)(var))
