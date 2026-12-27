import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
    cv.Optional("connected"): binary_sensor.binary_sensor_schema(device_class="connectivity", entity_category="diagnostic"),
    cv.Optional("display_temporarily_awake"): binary_sensor.binary_sensor_schema(icon="mdi:monitor-shimmer"),
    cv.Optional("filter_expired"): binary_sensor.binary_sensor_schema(device_class="problem", entity_category="diagnostic"),
    cv.Optional("filter_warning"): binary_sensor.binary_sensor_schema(device_class="problem", entity_category="diagnostic"),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    for key in ('connected', 'display_temporarily_awake', 'filter_expired', 'filter_warning'):
        if key in config:
            entity = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
