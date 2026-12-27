import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import CONF_ID
from . import GoveeH5106, CONF_GOVEE_H5106_ID, ns

DEPENDENCIES = ["govee_h5106"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H5106_ID): cv.use_id(GoveeH5106),
    cv.Optional("temperature"): sensor.sensor_schema(unit_of_measurement="°C", accuracy_decimals=2, device_class="temperature", state_class="measurement"),
    cv.Optional("humidity"): sensor.sensor_schema(unit_of_measurement="%", accuracy_decimals=2, device_class="humidity", state_class="measurement"),
    cv.Optional("pm25"): sensor.sensor_schema(unit_of_measurement="µg/m³", accuracy_decimals=0, device_class="pm25", state_class="measurement", icon="mdi:grain"),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H5106_ID])
    for key in ("temperature", "humidity", "pm25"):
        if key in config:
            entity = await sensor.new_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
