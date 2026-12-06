import esphome.codegen as cg
from esphome.components import number
import esphome.config_validation as cv
from esphome.const import (
    CONF_MAX_VALUE,
    CONF_MIN_VALUE,
    CONF_MODE,
    CONF_OFFSET,
    CONF_STEP,
    CONF_TYPE,
    CONF_UNIT_OF_MEASUREMENT,
)

from ..common import victron_ns
from ..hex_schema import (
    CONF_AVAILABLE_ALL,
    CONF_SCALE,
    TYPE_RANGES,
    final_validate_register_entity,
    register_keys,
    resolve_preset,
    setup_binding,
)

DEPENDENCIES = ["victron"]

CODEOWNERS = ["@KinDR007"]

HexNumber = victron_ns.class_("HexNumber", number.Number)


def _validate_range(config):
    if config[CONF_MIN_VALUE] > config[CONF_MAX_VALUE]:
        raise cv.Invalid("min_value must not be greater than max_value")
    low, high = TYPE_RANGES[config[CONF_TYPE]]
    scale = config[CONF_SCALE]
    offset = config[CONF_OFFSET]
    for key in (CONF_MIN_VALUE, CONF_MAX_VALUE):
        raw = round((config[key] - offset) / scale)
        if not low <= raw <= high:
            raise cv.Invalid(
                f"{key} {config[key]} does not fit type {config[CONF_TYPE]} with scale {scale}",
                [key],
            )
    return config


CONFIG_SCHEMA = cv.All(
    resolve_preset(writable=True, unit=True, limits=True, available_all=True),
    number.number_schema(HexNumber).extend(
        {
            **register_keys(scale=True, numeric=True),
            cv.Required(CONF_MIN_VALUE): cv.float_,
            cv.Required(CONF_MAX_VALUE): cv.float_,
            cv.Optional(CONF_STEP): cv.positive_float,
            cv.Optional(CONF_MODE, default="BOX"): cv.enum(
                number.NUMBER_MODES, upper=True
            ),
            cv.Optional(CONF_UNIT_OF_MEASUREMENT): cv.string_strict,
            cv.Optional(CONF_AVAILABLE_ALL, default=False): cv.boolean,
        }
    ),
    _validate_range,
)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def to_code(config):
    var = await number.new_number(
        config,
        min_value=config[CONF_MIN_VALUE],
        max_value=config[CONF_MAX_VALUE],
        step=config.get(CONF_STEP, config[CONF_SCALE]),
    )
    cg.add(var.set_scale(config[CONF_SCALE]))
    if config[CONF_OFFSET]:
        cg.add(var.set_offset(config[CONF_OFFSET]))
    if config[CONF_AVAILABLE_ALL]:
        cg.add(var.set_available_all(True))
    await setup_binding(var, config)
