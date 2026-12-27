import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import sensor
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]

SENSORS = {
    "temperature": sensor.sensor_schema(unit_of_measurement="°C", accuracy_decimals=1, device_class="temperature", state_class="measurement"),
    "control_temperature": sensor.sensor_schema(unit_of_measurement="°C", accuracy_decimals=1, device_class="temperature", state_class="measurement"),
    "cutoff_remaining": sensor.sensor_schema(icon="mdi:timer-outline", unit_of_measurement="min", accuracy_decimals=0, device_class="duration", state_class="measurement"),
    "warnings_raw": sensor.sensor_schema(accuracy_decimals=0, entity_category="diagnostic"),
}

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    **{cv.Optional(k): v for k, v in SENSORS.items()},
})
FINAL_VALIDATE_SCHEMA = validate_platform("sensor")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    for key in SENSORS:
        if key in config:
            entity = await sensor.new_sensor(config[key])
            cg.add(getattr(var, "set_" + key)(entity))
