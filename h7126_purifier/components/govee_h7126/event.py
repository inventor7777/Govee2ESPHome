import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import event
from . import CONF_HUB_ID, HUB_SCHEMA

DEPENDENCIES = ["govee_h7126"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("panel_interaction"): event.event_schema(device_class="button", icon="mdi:gesture-tap", entity_category="diagnostic"),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    if "panel_interaction" in config:
        entity = await event.new_event(config["panel_interaction"], event_types=["interaction"])
        cg.add(parent.set_panel_interaction(entity))
