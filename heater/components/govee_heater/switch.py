import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import switch
from . import CONF_GOVEE_HEATER_ID, GoveeHeater, ns, validate_platform

DEPENDENCIES = ["govee_heater"]

HeaterSwitch = ns.class_("HeaterSwitch", switch.Switch)
SWITCHES = {"child_lock": 5, "display_auto_off": 7, "display_sleep": 7}
SWITCH_ICONS = {"child_lock": "mdi:lock", "display_auto_off": "mdi:monitor-off", "display_sleep": "mdi:monitor-off"}

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(CONF_ID): cv.declare_id(cg.EntityBase),
    cv.GenerateID(CONF_GOVEE_HEATER_ID): cv.use_id(GoveeHeater),
    **{cv.Optional(k): switch.switch_schema(HeaterSwitch, entity_category="config", default_restore_mode="RESTORE_DEFAULT_OFF" if k in ("display_sleep", "display_auto_off") else "DISABLED", block_inverted=True, **({"icon": SWITCH_ICONS[k]} if k in SWITCH_ICONS else {})) for k in SWITCHES},
})
FINAL_VALIDATE_SCHEMA = validate_platform("switch")

async def to_code(config):
    var = await cg.get_variable(config[CONF_GOVEE_HEATER_ID])
    for key, command in SWITCHES.items():
        if key in config:
            entity = await switch.new_switch(config[key], var, command)
            cg.add(var.set_switch(command, entity))
