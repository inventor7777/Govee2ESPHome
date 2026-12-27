import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import climate
from esphome.const import CONF_ID
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]
HeaterClimate = ns.class_("HeaterClimate", climate.Climate)
CONFIG_SCHEMA = climate.climate_schema(HeaterClimate).extend({
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    cv.Required("thermostat_id"): cv.use_id(climate.Climate),
    cv.Required("auto_mode_output"): cv.returning_lambda,
})
FINAL_VALIDATE_SCHEMA = validate_platform("climate")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    entity = cg.new_Pvariable(config[CONF_ID], var)
    await climate.register_climate(entity, config)
    thermostat = await cg.get_variable(config["thermostat_id"])
    cg.add(entity.set_thermostat(thermostat))
    output = await cg.process_lambda(
        config["auto_mode_output"],
        [(cg.bool_, "heating"), (cg.float_, "target"), (cg.float_, "current")],
        return_type=cg.int_,
    )
    cg.add(entity.set_auto_mode_output(output))
    cg.add(var.set_climate(entity))
