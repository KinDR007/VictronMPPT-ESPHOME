import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.const import CONF_ON_VALUE, CONF_TYPE

from ..common import victron_ns
from ..hex_schema import (
    CONF_BITMASK,
    TYPE_RANGES,
    final_validate_register_entity,
    register_keys,
    resolve_preset,
    setup_binding,
)

DEPENDENCIES = ["victron"]

CODEOWNERS = ["@KinDR007"]

CONF_OFF_VALUE = "off_value"

HexSwitch = victron_ns.class_("HexSwitch", switch.Switch)


def _validate_values(config):
    low, high = TYPE_RANGES[config[CONF_TYPE]]
    for key in (CONF_ON_VALUE, CONF_OFF_VALUE):
        if not low <= config[key] <= high:
            raise cv.Invalid(f"{key} does not fit type {config[CONF_TYPE]}", [key])
    if config[CONF_ON_VALUE] == config[CONF_OFF_VALUE] and not config[CONF_BITMASK]:
        raise cv.Invalid("on_value and off_value must differ", [CONF_OFF_VALUE])
    if config[CONF_BITMASK] > high:
        raise cv.Invalid(
            f"bitmask does not fit type {config[CONF_TYPE]}", [CONF_BITMASK]
        )
    return config


CONFIG_SCHEMA = cv.All(
    resolve_preset(writable=True, scale=False),
    switch.switch_schema(HexSwitch).extend(
        {
            **register_keys(numeric=True),
            cv.Optional(CONF_ON_VALUE, default=1): cv.int_,
            cv.Optional(CONF_OFF_VALUE, default=0): cv.int_,
            # Non-zero: switch these bits of the register, keep the others
            cv.Optional(CONF_BITMASK, default=0): cv.hex_uint32_t,
        }
    ),
    _validate_values,
)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def to_code(config):
    var = await switch.new_switch(config)
    cg.add(var.set_on_value(config[CONF_ON_VALUE]))
    cg.add(var.set_off_value(config[CONF_OFF_VALUE]))
    cg.add(var.set_bitmask(config[CONF_BITMASK]))
    await setup_binding(var, config)
