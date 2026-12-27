import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import event
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]


CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    cv.Optional("panel_interaction"): event.event_schema(device_class="button", entity_category="diagnostic", icon="mdi:gesture-tap"),
    cv.Optional("light_button"): event.event_schema(device_class="button", icon="mdi:lightbulb"),
})
FINAL_VALIDATE_SCHEMA = validate_platform("event")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    if "panel_interaction" in config:
        entity = await event.new_event(config["panel_interaction"], event_types=["interaction"])
        cg.add(var.set_panel_interaction(entity))
    if "light_button" in config:
        entity = await event.new_event(config["light_button"], event_types=["toggle"] if config["_model"] == "H7131" else ["turn_on", "turn_off", "toggle"])
        cg.add(var.set_light_button(entity))
