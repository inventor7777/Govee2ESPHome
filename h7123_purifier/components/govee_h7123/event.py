import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import event
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
    cv.Optional("panel_interaction"): event.event_schema(device_class="button", icon="mdi:gesture-tap", entity_category="diagnostic"),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    if "panel_interaction" in config:
        entity = await event.new_event(config["panel_interaction"], event_types=["interaction"])
        cg.add(var.set_panel_interaction(entity))
