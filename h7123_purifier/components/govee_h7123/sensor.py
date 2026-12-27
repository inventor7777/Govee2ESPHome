import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import CONF_ID
from . import GoveeH7123, CONF_GOVEE_H7123_ID, ns

DEPENDENCIES = ["govee_h7123"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H7123_ID): cv.use_id(GoveeH7123),
    cv.Optional("pm25"): sensor.sensor_schema(icon="mdi:grain", accuracy_decimals=0, unit_of_measurement="µg/m³", device_class="pm25", state_class="measurement"),
    cv.Optional("filter_life"): sensor.sensor_schema(icon="mdi:air-filter", accuracy_decimals=0, unit_of_measurement="%", state_class="measurement"),
    cv.Optional("filter_use_counter"): sensor.sensor_schema(icon="mdi:air-filter", accuracy_decimals=0, state_class="total_increasing", entity_category="diagnostic").extend({cv.Optional("disabled_by_default", default=True): cv.boolean}),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H7123_ID])
    for key in ('pm25', 'filter_life', 'filter_use_counter'):
        if key in config:
            entity = await sensor.new_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
