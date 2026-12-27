import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import binary_sensor
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]

BINARY = {"display_visible": None, "display_temporarily_awake": None, "appliance_running": "running", "fault": "problem", "connected": "connectivity", "overheat": "problem", "tip_over": "problem", "sensor_fault": "problem", "auto_shutdown": "problem"}

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    cv.Optional("auto_reflect_active"): binary_sensor.binary_sensor_schema(entity_category="diagnostic"),
    **{cv.Optional(k): binary_sensor.binary_sensor_schema(**({"icon": "mdi:monitor-shimmer" if k == "display_temporarily_awake" else "mdi:monitor"} if v is None else {"device_class": v, "entity_category": "diagnostic"})) for k, v in BINARY.items()},
})
FINAL_VALIDATE_SCHEMA = validate_platform("binary_sensor")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    for key in (*BINARY, "auto_reflect_active"):
        if key in config:
            entity = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
