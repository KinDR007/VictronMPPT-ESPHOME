import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.const import CONF_TYPE, CONF_UPDATE_INTERVAL, CONF_VALUE

from ..common import victron_ns
from ..hex_schema import (
    INTERVAL_NEVER,
    TYPE_RANGES,
    final_validate_register_entity,
    register_keys,
    resolve_preset,
    setup_binding,
)

DEPENDENCIES = ["victron"]

CODEOWNERS = ["@KinDR007"]

HexButton = victron_ns.class_("HexButton", button.Button)


def _validate_value(config):
    low, high = TYPE_RANGES[config[CONF_TYPE]]
    if not low <= config[CONF_VALUE] <= high:
        raise cv.Invalid(f"value does not fit type {config[CONF_TYPE]}", [CONF_VALUE])
    return config


_KEYS = register_keys(numeric=True)
# A button only writes
_KEYS.pop(cv.Optional(CONF_UPDATE_INTERVAL))

CONFIG_SCHEMA = cv.All(
    resolve_preset(writable=True, scale=False, interval=False),
    button.button_schema(HexButton).extend(
        {
            **_KEYS,
            cv.Required(CONF_VALUE): cv.int_,
        }
    ),
    _validate_value,
)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def to_code(config):
    var = await button.new_button(config)
    cg.add(var.set_value(config[CONF_VALUE]))
    cg.add(var.set_update_interval(INTERVAL_NEVER))
    await setup_binding(var, config)
