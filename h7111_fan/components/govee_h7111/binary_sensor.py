import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_INTERNAL
from esphome.components import binary_sensor
from . import GoveeH7111, CONF_HUB_ID
DEPENDENCIES = ["govee_h7111"]
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_HUB_ID): cv.use_id(GoveeH7111),
    cv.Optional("connected"): binary_sensor.binary_sensor_schema(entity_category="diagnostic", device_class="connectivity"),
    cv.Optional("motor_running"): binary_sensor.binary_sensor_schema(entity_category="diagnostic", device_class="running"),
    cv.Optional("auto_reflect_active"): binary_sensor.binary_sensor_schema(entity_category="diagnostic"),
    cv.Optional("display_visible"): binary_sensor.binary_sensor_schema(icon="mdi:monitor").extend({
        cv.Optional(CONF_INTERNAL, default=True): cv.boolean,
    }),
})
async def to_code(config):
    hub = await cg.get_variable(config[CONF_HUB_ID])
    for key in ('connected', 'motor_running', 'display_visible', 'auto_reflect_active'):
        if key in config:
            var = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(hub, "set_" + key)(var))
