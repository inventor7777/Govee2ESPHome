import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import CONF_ID
from . import GoveeH5106, CONF_GOVEE_H5106_ID, ns

DEPENDENCIES = ["govee_h5106"]

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_H5106_ID): cv.use_id(GoveeH5106),
    cv.Optional("connected"): binary_sensor.binary_sensor_schema(device_class="connectivity", entity_category="diagnostic"),
})

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_H5106_ID])
    if "connected" in config:
        entity = await binary_sensor.new_binary_sensor(config["connected"])
        cg.add(var.set_connected(entity))
