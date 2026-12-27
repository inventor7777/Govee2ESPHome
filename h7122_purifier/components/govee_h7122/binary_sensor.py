import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import binary_sensor
from . import CONF_HUB_ID, HUB_SCHEMA

DEPENDENCIES = ["govee_h7122"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("connected"): binary_sensor.binary_sensor_schema(device_class="connectivity", entity_category="diagnostic"),
    cv.Optional("filter_expired"): binary_sensor.binary_sensor_schema(device_class="problem", entity_category="diagnostic"),
    cv.Optional("filter_warning"): binary_sensor.binary_sensor_schema(device_class="problem", entity_category="diagnostic"),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    for key in ("connected", "filter_expired", "filter_warning"):
        if key in config:
            entity = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(parent, "set_" + key)(entity))
