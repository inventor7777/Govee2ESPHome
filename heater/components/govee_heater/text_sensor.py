import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import text_sensor
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]


CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    cv.Optional("mcu_firmware_version"): text_sensor.text_sensor_schema(entity_category="diagnostic", icon="mdi:chip"),
})
FINAL_VALIDATE_SCHEMA = validate_platform("text_sensor")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    for key in ('mcu_firmware_version',):
        if key in config:
            entity = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
