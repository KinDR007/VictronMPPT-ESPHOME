import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import CONF_TYPE

from . import CONF_VICTRON_ID, VICTRON_COMPONENT_SCHEMA
from .common import victron_ns
from .hex_schema import (
    CONF_BITMASK,
    CONF_REGISTER,
    TYPE_RANGES,
    dispatch,
    final_validate_register_entity,
    register_keys,
    resolve_preset,
    setup_binding,
)

DEPENDENCIES = ["victron"]

CODEOWNERS = ["@KinDR007"]

CONF_LOAD_STATE = "load_state"
CONF_RELAY_STATE = "relay_state"

BINARY_SENSOR_DEFS = {
    CONF_LOAD_STATE: {},
    CONF_RELAY_STATE: {},
}

HexBinarySensor = victron_ns.class_("HexBinarySensor", binary_sensor.BinarySensor)

TEXT_MODE_SCHEMA = VICTRON_COMPONENT_SCHEMA.extend(
    {
        cv.Optional(key): binary_sensor.binary_sensor_schema(**kwargs)
        for key, kwargs in BINARY_SENSOR_DEFS.items()
    }
)


def _validate_bitmask(config):
    low, high = TYPE_RANGES[config[CONF_TYPE]]
    # All bits of the raw value, also of signed types (sn16: 0xFFFF)
    bits = high - low if low < 0 else high
    if config[CONF_BITMASK] > bits:
        raise cv.Invalid(
            f"bitmask does not fit type {config[CONF_TYPE]}", [CONF_BITMASK]
        )
    return config


REGISTER_SCHEMA = cv.All(
    resolve_preset(scale=False, readable=True),
    binary_sensor.binary_sensor_schema(HexBinarySensor).extend(
        {
            **register_keys(numeric=True),
            # 0: any non-zero value is "on"
            cv.Optional(CONF_BITMASK, default=0): cv.hex_uint32_t,
        }
    ),
    _validate_bitmask,
)

CONFIG_SCHEMA = dispatch(REGISTER_SCHEMA, TEXT_MODE_SCHEMA)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def register_to_code(config):
    var = await binary_sensor.new_binary_sensor(config)
    cg.add(var.set_bitmask(config[CONF_BITMASK]))
    await setup_binding(var, config)


def to_code(config):
    if CONF_REGISTER in config:
        yield register_to_code(config)
        return
    hub = yield cg.get_variable(config[CONF_VICTRON_ID])
    count = 0
    for key in BINARY_SENSOR_DEFS:
        if key in config:
            count += 1
            conf = config[key]
            sens = yield binary_sensor.new_binary_sensor(conf)
            cg.add(getattr(hub, f"set_{key}_binary_sensor")(sens))
            cg.add(hub.add_timeout_binary_sensor(sens))
    if count > 0:
        cg.add(hub.reserve_staged_binaries(count))
