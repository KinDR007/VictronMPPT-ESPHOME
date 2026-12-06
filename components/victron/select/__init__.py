import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv
from esphome.const import CONF_OPTIONS

from ..common import victron_ns
from ..hex_schema import (
    CONF_MASK,
    OPTIONS_SCHEMA,
    final_validate_register_entity,
    raw_in_type,
    register_keys,
    resolve_preset,
    setup_binding,
)

DEPENDENCIES = ["victron"]

CODEOWNERS = ["@KinDR007"]

HexSelect = victron_ns.class_("HexSelect", select.Select)


def _validate_options(config):
    labels = list(config[CONF_OPTIONS].values())
    if not labels:
        raise cv.Invalid("At least one option is needed", [CONF_OPTIONS])
    if len(set(labels)) != len(labels):
        raise cv.Invalid("Option labels must be unique", [CONF_OPTIONS])
    return config


def _validate_mask(config):
    mask = config.get(CONF_MASK)
    if mask is None:
        return config
    for raw in config[CONF_OPTIONS]:
        if raw & ~mask:
            raise cv.Invalid(f"Option {raw} has bits outside the mask", [CONF_OPTIONS])
    return config


CONFIG_SCHEMA = cv.All(
    resolve_preset(writable=True, scale=False, options=True, mask=True),
    select.select_schema(HexSelect).extend(
        {
            **register_keys(numeric=True),
            # {raw: label}; presets bring the enum labels
            cv.Required(CONF_OPTIONS): OPTIONS_SCHEMA,
            # Bits of the register that carry the options, the others are kept when writing
            cv.Optional(CONF_MASK): cv.hex_uint32_t,
        }
    ),
    raw_in_type,
    _validate_options,
    _validate_mask,
)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def to_code(config):
    options = config[CONF_OPTIONS]
    var = await select.new_select(config, options=list(options.values()))
    cg.add(var.set_values(list(options.keys())))
    if CONF_MASK in config:
        cg.add(var.set_mask(config[CONF_MASK]))
    await setup_binding(var, config)
