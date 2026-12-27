import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import text_sensor
from . import CONF_HUB_ID, HUB_SCHEMA

DEPENDENCIES = ["govee_h7122"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("mcu_firmware_version"): text_sensor.text_sensor_schema(icon="mdi:chip", entity_category="diagnostic"),
    cv.Optional("mcu_hardware_version"): text_sensor.text_sensor_schema(icon="mdi:chip", entity_category="diagnostic"),
    cv.Optional("panel_timer"): text_sensor.text_sensor_schema(icon="mdi:timer-outline"),
    cv.Optional("air_quality"): text_sensor.text_sensor_schema(icon="mdi:grain"),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    for key in ("mcu_firmware_version", "mcu_hardware_version", "air_quality", "panel_timer"):
        if key in config:
            entity = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(parent, "set_" + key)(entity))
