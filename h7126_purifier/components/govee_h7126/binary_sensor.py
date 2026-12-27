import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import binary_sensor
from . import CONF_HUB_ID, HUB_SCHEMA

DEPENDENCIES = ["govee_h7126"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("display_temporarily_awake"): binary_sensor.binary_sensor_schema(icon="mdi:monitor-shimmer"),
    cv.Optional("connected"): binary_sensor.binary_sensor_schema(device_class="connectivity", entity_category="diagnostic"),
    **{cv.Optional(k): binary_sensor.binary_sensor_schema(device_class="problem", entity_category="diagnostic") for k in ("filter_warning", "filter_expired", "motor_fault")},
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    for key in ("display_temporarily_awake", "connected", "filter_warning", "filter_expired", "motor_fault"):
        if key in config:
            entity = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(parent, "set_" + key)(entity))
