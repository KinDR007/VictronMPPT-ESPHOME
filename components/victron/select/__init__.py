import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv
from esphome.const import CONF_OPTIONS

from ..common import victron_ns
from ..hex_schema import (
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


CONFIG_SCHEMA = cv.All(
    resolve_preset(writable=True, scale=False, options=True),
    select.select_schema(HexSelect).extend(
        {
            **register_keys(numeric=True),
            # {raw: label}; presets bring the enum labels
            cv.Required(CONF_OPTIONS): OPTIONS_SCHEMA,
        }
    ),
    raw_in_type,
    _validate_options,
)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def to_code(config):
    options = config[CONF_OPTIONS]
    var = await select.new_select(config, options=list(options.values()))
    cg.add(var.set_values(list(options.keys())))
    await setup_binding(var, config)
