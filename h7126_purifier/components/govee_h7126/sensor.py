import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import sensor
from . import CONF_HUB_ID, HUB_SCHEMA

DEPENDENCIES = ["govee_h7126"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.Optional("filter_life"): sensor.sensor_schema(icon="mdi:air-filter", unit_of_measurement="%", accuracy_decimals=0, state_class="measurement"),
}).extend(HUB_SCHEMA)

async def to_code(config):
    parent = await cg.get_variable(config[CONF_HUB_ID])
    if "filter_life" in config:
        entity = await sensor.new_sensor(config["filter_life"])
        cg.add(parent.set_filter_life(entity))
