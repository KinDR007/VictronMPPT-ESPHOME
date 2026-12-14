"""Shared schema of the entities bound to a VE.Direct HEX register."""

from __future__ import annotations

import logging
import math

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import (
    CONF_ACCURACY_DECIMALS,
    CONF_DEVICE_CLASS,
    CONF_MAX_VALUE,
    CONF_MIN_VALUE,
    CONF_OFFSET,
    CONF_OPTIONS,
    CONF_PRESET,
    CONF_PROTOCOL,
    CONF_STATE_CLASS,
    CONF_STEP,
    CONF_TYPE,
    CONF_UNIT_OF_MEASUREMENT,
    CONF_UPDATE_INTERVAL,
)
from esphome.core import CORE
import esphome.final_validate as fv

from .common import (
    CONF_DEVICE_FAMILY,
    CONF_HEX,
    CONF_VICTRON_ID,
    PROTOCOL_HEX,
    VictronComponent,
    victron_ns,
)
from .hex_registers import PRESETS

try:
    from esphome.components.const import CONF_SCALE
except ImportError:  # ESPHome < 2027.1
    CONF_SCALE = "scale"

_LOGGER = logging.getLogger(__name__)

CONF_REGISTER = "register"
CONF_NVM = "nvm"
CONF_BITMASK = "bitmask"
CONF_AVAILABLE_ALL = "available_all"
CONF_MASK = "mask"

HexType = victron_ns.namespace("hex").enum("Type", is_class=True)
HEX_TYPES = {
    "un8": HexType.UN8,
    "sn8": HexType.SN8,
    "un16": HexType.UN16,
    "sn16": HexType.SN16,
    "un24": HexType.UN24,
    "un32": HexType.UN32,
    "sn32": HexType.SN32,
    "string": HexType.STRING,
}
NUMERIC_TYPES = [t for t in HEX_TYPES if t != "string"]
TYPE_RANGES = {
    "un8": (0, 0xFF),
    "sn8": (-0x80, 0x7F),
    "un16": (0, 0xFFFF),
    "sn16": (-0x8000, 0x7FFF),
    "un24": (0, 0xFFFFFF),
    "un32": (0, 0xFFFFFFFF),
    "sn32": (-0x80000000, 0x7FFFFFFF),
}
# Types whose highest value is the "not available" marker (hex_codec is_not_available)
NOT_AVAILABLE_TYPES = ("un16", "sn16", "un32", "sn32")
INTERVAL_NEVER = 4294967295

# Home Assistant device class per preset unit
DEVICE_CLASSES = {
    "V": "voltage",
    "A": "current",
    "W": "power",
    "°C": "temperature",
    "kWh": "energy",
}


def hub_family(hub_id) -> str | None:
    """device_family of the hub an entity belongs to, read from the raw configuration
    because the hub is validated after its entities."""
    hubs = CORE.raw_config.get("victron") if CORE.raw_config else None
    if isinstance(hubs, dict):
        hubs = [hubs]
    if not isinstance(hubs, list):
        return None
    hubs = [hub for hub in hubs if isinstance(hub, dict)]
    if hub_id is not None:
        hubs = [hub for hub in hubs if str(hub.get("id")) == str(hub_id)]
    if len(hubs) != 1:
        return None
    hex_config = hubs[0].get(CONF_HEX)
    return hex_config.get(CONF_DEVICE_FAMILY) if isinstance(hex_config, dict) else None


def find_preset(name: str, family: str | None = None) -> tuple[str, dict]:
    """Finds a preset by `name` or `family/name`, preferring the hub's `family`;
    returns (family, preset)."""
    if "/" in name:
        family, _, key = name.partition("/")
        if family not in PRESETS or key not in PRESETS[family]:
            raise cv.Invalid(f"Unknown register preset '{name}'")
        return family, PRESETS[family][key]
    if family in PRESETS and name in PRESETS[family]:
        return family, PRESETS[family][name]
    matches = {f: presets[name] for f, presets in PRESETS.items() if name in presets}
    if not matches:
        raise cv.Invalid(f"Unknown register preset '{name}'")
    # The same register in several families is not ambiguous
    if len({repr(preset) for preset in matches.values()}) > 1:
        options = ", ".join(f"{f}/{name}" for f in matches)
        raise cv.Invalid(
            f"Register preset '{name}' differs between product families: set 'device_family' "
            f"in the hex section of the victron hub or use one of: {options}"
        )
    return next(iter(matches.items()))


def resolve_preset(
    *,
    writable: bool = False,
    scale: bool = True,
    interval: bool = True,
    unit: bool = False,
    options: bool = False,
    limits: bool = False,
    available_all: bool = False,
    mask: bool = False,
    register_only: bool = False,
    readable: bool = False,
):
    """Fills the keys of `preset:` that the entity or action accepts; keys set
    in the configuration win."""

    def validator(config):
        if not isinstance(config, dict) or CONF_PRESET not in config:
            return config
        _, preset = find_preset(
            cv.string(config[CONF_PRESET]), hub_family(config.get(CONF_VICTRON_ID))
        )
        if writable and preset["access"] == "r":
            raise cv.Invalid(
                f"Register preset '{config[CONF_PRESET]}' is read-only", [CONF_PRESET]
            )
        if readable and preset["access"] == "w":
            raise cv.Invalid(
                f"Register preset '{config[CONF_PRESET]}' is write-only", [CONF_PRESET]
            )
        config = dict(config)
        config.setdefault(CONF_REGISTER, preset["register"])
        if register_only:
            return config
        config.setdefault(CONF_TYPE, preset["type"])
        config.setdefault(CONF_NVM, preset.get("nvm", False))
        if scale and "scale" in preset:
            config.setdefault(CONF_SCALE, preset["scale"])
        if scale and "offset" in preset:
            config.setdefault(CONF_OFFSET, preset["offset"])
        if unit and "unit" in preset:
            config.setdefault(CONF_UNIT_OF_MEASUREMENT, preset["unit"])
            if (device_class := DEVICE_CLASSES.get(preset["unit"])) is not None:
                config.setdefault(CONF_DEVICE_CLASS, device_class)
                # Energy counters are totals for Home Assistant
                if device_class == "energy" and not limits:
                    config.setdefault(CONF_STATE_CLASS, "total_increasing")
        if options and "options" in preset:
            config.setdefault(CONF_OPTIONS, preset["options"])
        if available_all and "available_all" in preset:
            config.setdefault(CONF_AVAILABLE_ALL, preset["available_all"])
        if mask and "mask" in preset:
            config.setdefault(CONF_MASK, preset["mask"])
        if limits:
            step = preset.get("scale", 1)
            offset = preset.get("offset", 0)
            low, high = TYPE_RANGES[preset["type"]]
            # The highest raw value of these types means "not available"
            if preset["type"] in NOT_AVAILABLE_TYPES and not preset.get(
                "available_all"
            ):
                high -= 1
            config.setdefault(
                CONF_MIN_VALUE, round(preset.get("min", low) * step + offset, 6)
            )
            config.setdefault(
                CONF_MAX_VALUE, round(preset.get("max", high) * step + offset, 6)
            )
            config.setdefault(CONF_STEP, step)
        # Write-only registers cannot be read back
        if interval and preset["access"] == "w":
            config.setdefault(CONF_UPDATE_INTERVAL, "never")
        return config

    return validator


def default_accuracy(config):
    """Shows as many decimals as the register scale has (0.01 -> 2)."""
    if not isinstance(config, dict) or CONF_ACCURACY_DECIMALS in config:
        return config
    scale = abs(float(config.get(CONF_SCALE, 1)))
    decimals = max(0, math.ceil(-math.log10(scale) - 1e-9)) if 0 < scale < 1 else 0
    return {**config, CONF_ACCURACY_DECIMALS: decimals}


def preset_access(config) -> str | None:
    """Access of the preset of a resolved configuration (r, rw, w), None without preset."""
    if CONF_PRESET not in config:
        return None
    _, preset = find_preset(
        config[CONF_PRESET], hub_family(config.get(CONF_VICTRON_ID))
    )
    return preset["access"]


def _nonzero_scale(value):
    value = cv.float_(value)
    if value == 0:
        raise cv.Invalid("scale must not be 0")
    return value


def _entity_update_interval(value):
    # 0 is reserved for "the interval of the hub"; newer ESPHome would turn it into 1 ms
    never = isinstance(value, str) and value.lower() == "never"
    if (
        not never
        and cv.positive_time_period_milliseconds(value).total_milliseconds == 0
    ):
        raise cv.Invalid(
            "update_interval must be at least 1ms; use 'never' for registers that are not polled"
        )
    return cv.update_interval(value)


def register_keys(*, scale: bool = False, numeric: bool = False) -> dict:
    keys = {
        cv.GenerateID(CONF_VICTRON_ID): cv.use_id(VictronComponent),
        cv.Optional(CONF_PRESET): cv.string,
        cv.Required(CONF_REGISTER): cv.hex_uint16_t,
        cv.Required(CONF_TYPE): cv.one_of(
            *(NUMERIC_TYPES if numeric else HEX_TYPES), lower=True
        ),
        cv.Optional(CONF_UPDATE_INTERVAL): _entity_update_interval,
        cv.Optional(CONF_NVM, default=False): cv.boolean,
    }
    if scale:
        keys[cv.Optional(CONF_SCALE, default=1.0)] = _nonzero_scale
        keys[cv.Optional(CONF_OFFSET, default=0.0)] = cv.float_
    return keys


OPTIONS_SCHEMA = cv.Schema({cv.int_: cv.string_strict})


def raw_in_type(config):
    """Checks raw values (options, on/off values) against the register type."""
    low, high = TYPE_RANGES.get(config[CONF_TYPE], (None, None))
    if low is None:
        return config
    for raw in config.get(CONF_OPTIONS, {}):
        if not low <= raw <= high:
            raise cv.Invalid(
                f"Option {raw} does not fit type {config[CONF_TYPE]}", [CONF_OPTIONS]
            )
    return config


def validate_mask(config):
    """The mask fits the register type and every option lies inside it."""
    mask = config.get(CONF_MASK)
    if mask is None:
        return config
    low, high = TYPE_RANGES.get(config[CONF_TYPE], (None, None))
    if low is not None and mask > high - low:
        raise cv.Invalid(
            f"Mask 0x{mask:X} does not fit type {config[CONF_TYPE]}", [CONF_MASK]
        )
    for raw in config.get(CONF_OPTIONS, {}):
        if raw & ~mask:
            origin = (
                " of the preset, set `mask` to change it"
                if CONF_PRESET in config
                else ""
            )
            raise cv.Invalid(
                f"Option {raw} has bits outside the mask 0x{mask:X}{origin}",
                [CONF_OPTIONS],
            )
    return config


def dispatch(hex_schema, text_schema):
    """Register entities (with `register:` or `preset:`) and Text-mode entities share a platform."""

    def validator(config):
        if isinstance(config, dict) and (
            CONF_REGISTER in config or CONF_PRESET in config
        ):
            return hex_schema(config)
        return text_schema(config)

    return validator


def final_validate_register_entity(config) -> None:
    """Register entities need `protocol: hex` on their hub; presets should match its family."""
    if CONF_REGISTER not in config:
        return
    full_config = fv.full_config.get()
    hub_path = full_config.get_path_for_id(config[CONF_VICTRON_ID])[:-1]
    hub = full_config.get_config_for_path(hub_path)
    if hub.get(CONF_PROTOCOL) != PROTOCOL_HEX:
        raise cv.Invalid(
            f"Register 0x{config[CONF_REGISTER]:04X} needs 'protocol: hex' on victron hub '{config[CONF_VICTRON_ID]}'"
        )
    family = hub.get(CONF_HEX, {}).get(CONF_DEVICE_FAMILY)
    preset = config.get(CONF_PRESET)
    prefix, _, name = (preset or "").rpartition("/")
    if (
        family
        and preset
        and ((prefix and prefix != family) or name not in PRESETS[family])
    ):
        _LOGGER.warning(
            "Register preset '%s' is not known for device family '%s'",
            preset,
            family,
        )


async def setup_binding(var, config):
    """Common setters of a register binding and its registration at the hub."""
    hub = await cg.get_variable(config[CONF_VICTRON_ID])
    cg.add(var.set_register(config[CONF_REGISTER]))
    cg.add(var.set_type(HEX_TYPES[config[CONF_TYPE]]))
    cg.add(var.set_nvm(config[CONF_NVM]))
    if (interval := config.get(CONF_UPDATE_INTERVAL)) is not None:
        cg.add(var.set_update_interval(interval))
    cg.add(hub.register_hex_binding(var))
    return hub
