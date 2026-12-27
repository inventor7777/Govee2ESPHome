import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
    cv.Optional("air_quality"): text_sensor.text_sensor_schema(icon="mdi:grain"),
    cv.Optional("mcu_firmware_version"): text_sensor.text_sensor_schema(entity_category="diagnostic", icon="mdi:chip"),
    cv.Optional("mcu_hardware_version"): text_sensor.text_sensor_schema(entity_category="diagnostic", icon="mdi:chip"),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    for key in ('air_quality', 'mcu_firmware_version', 'mcu_hardware_version'):
        if key in config:
            entity = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
