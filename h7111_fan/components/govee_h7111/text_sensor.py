import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import text_sensor
from . import GoveeH7111, CONF_HUB_ID
DEPENDENCIES = ["govee_h7111"]
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7111),
    cv.Optional("mcu_firmware_version"): text_sensor.text_sensor_schema(entity_category="diagnostic", icon="mdi:chip"),
    cv.Optional("mcu_hardware_version"): text_sensor.text_sensor_schema(entity_category="diagnostic", icon="mdi:chip"),
})
async def to_code(config):
    hub = await cg.get_variable(config[CONF_HUB_ID])
    for key in ('mcu_firmware_version', 'mcu_hardware_version'):
        if key in config:
            var = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(hub, "set_" + key)(var))
