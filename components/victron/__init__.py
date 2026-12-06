import inspect

from esphome import automation
import esphome.codegen as cg
from esphome.components import uart
import esphome.config_validation as cv
from esphome.const import (
    CONF_ID,
    CONF_KEEPALIVE,
    CONF_PROTOCOL,
    CONF_THROTTLE,
    CONF_TIMEOUT,
    CONF_TRIGGER_ID,
    CONF_TYPE,
    CONF_UPDATE_INTERVAL,
    CONF_VALUE,
)
from esphome.core import CORE

from .common import (
    CONF_DEVICE_FAMILY,
    CONF_HEX,
    CONF_VICTRON_ID,
    PROTOCOL_HEX,
    PROTOCOL_TEXT,
    VictronComponent,
    victron_ns,
)
from .hex_registers import PRESETS
from .hex_schema import (
    CONF_NVM,
    CONF_PRESET,
    CONF_REGISTER,
    HEX_TYPES,
    NUMERIC_TYPES,
    TYPE_RANGES,
    resolve_preset,
)

AUTO_LOAD = ["binary_sensor", "sensor", "text_sensor"]

DEPENDENCIES = ["uart"]

CODEOWNERS = ["@KinDR007"]
DOMAIN = "victron"

MULTI_CONF = True

CONF_VALIDATE_CHECKSUM = "validate_checksum"
CONF_REQUEST_TIMEOUT = "request_timeout"
CONF_RETRIES = "retries"
CONF_MIN_WRITE_INTERVAL = "min_write_interval"
CONF_ON_HEX_FRAME = "on_hex_frame"
CONF_ON_ASYNC = "on_async"

HexFrameTrigger = victron_ns.class_(
    "HexFrameTrigger", automation.Trigger.template(cg.std_string)
)
AsyncTrigger = victron_ns.class_(
    "AsyncTrigger",
    automation.Trigger.template(cg.uint16, cg.std_vector.template(cg.uint8)),
)
SetRegisterAction = victron_ns.class_("SetRegisterAction", automation.Action)
GetRegisterAction = victron_ns.class_("GetRegisterAction", automation.Action)

VICTRON_COMPONENT_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_VICTRON_ID): cv.use_id(VictronComponent),
    }
)

HEX_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_UPDATE_INTERVAL, default="10s"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(milliseconds=100)),
        ),
        cv.Optional(CONF_REQUEST_TIMEOUT, default="500ms"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(milliseconds=100)),
        ),
        cv.Optional(CONF_RETRIES, default=2): cv.int_range(min=0, max=5),
        # Phoenix Inverters hibernate after 24 s without VE.Direct traffic; 0s disables
        cv.Optional(
            CONF_KEEPALIVE, default="20s"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(
            CONF_MIN_WRITE_INTERVAL, default="60s"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_DEVICE_FAMILY): cv.one_of(*PRESETS, lower=True),
    }
)

CONFIG_SCHEMA = cv.All(
    cv.require_esphome_version(2024, 6, 0),
    uart.UART_DEVICE_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(VictronComponent),
            cv.Optional(
                CONF_THROTTLE, default="1s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_VALIDATE_CHECKSUM, default=True): cv.boolean,
            # Text-mode sensors become unknown without data; 0s disables
            cv.Optional(
                CONF_TIMEOUT, default="120s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_PROTOCOL, default=PROTOCOL_TEXT): cv.one_of(
                PROTOCOL_TEXT, PROTOCOL_HEX, lower=True
            ),
            cv.Optional(CONF_HEX, default={}): HEX_SCHEMA,
            cv.Optional(CONF_ON_HEX_FRAME): automation.validate_automation(
                {cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(HexFrameTrigger)}
            ),
            cv.Optional(CONF_ON_ASYNC): automation.validate_automation(
                {cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(AsyncTrigger)}
            ),
        }
    ),
)


def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    yield cg.register_component(var, config)
    yield uart.register_uart_device(var, config)

    cg.add(var.set_throttle(config[CONF_THROTTLE]))
    cg.add(var.set_validate_checksum(config[CONF_VALIDATE_CHECKSUM]))
    cg.add(var.set_data_timeout(config[CONF_TIMEOUT]))

    if config[CONF_PROTOCOL] == PROTOCOL_HEX:
        hex_config = config[CONF_HEX]
        cg.add(var.set_hex_mode(True))
        cg.add(var.set_hex_update_interval(hex_config[CONF_UPDATE_INTERVAL]))
        cg.add(var.set_hex_request_timeout(hex_config[CONF_REQUEST_TIMEOUT]))
        cg.add(var.set_hex_retries(hex_config[CONF_RETRIES]))
        cg.add(var.set_hex_keepalive(hex_config[CONF_KEEPALIVE]))
        cg.add(var.set_hex_min_write_interval(hex_config[CONF_MIN_WRITE_INTERVAL]))

    for conf in config.get(CONF_ON_HEX_FRAME, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        yield automation.build_automation(trigger, [(cg.std_string, "frame")], conf)
    for conf in config.get(CONF_ON_ASYNC, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        yield automation.build_automation(
            trigger,
            [(cg.uint16, "register_id"), (cg.std_vector.template(cg.uint8), "value")],
            conf,
        )


def _final_validate(config):
    # The host platform uses a serial port instead of pins
    pins = not CORE.is_host
    uart.final_validate_device_schema(
        DOMAIN,
        baud_rate=19200,
        require_rx=pins,
        require_tx=pins and config[CONF_PROTOCOL] == PROTOCOL_HEX,
    )(config)
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


def _validate_set_value(config):
    """A fixed value must fit the register type; lambdas are checked when written."""
    value = config[CONF_VALUE]
    if isinstance(value, int):
        low, high = TYPE_RANGES[config[CONF_TYPE]]
        if not low <= value <= high:
            raise cv.Invalid(
                f"value {value} does not fit type {config[CONF_TYPE]}", [CONF_VALUE]
            )
    return config


SET_REGISTER_SCHEMA = cv.All(
    resolve_preset(writable=True, scale=False, interval=False),
    cv.Schema(
        {
            cv.GenerateID(): cv.use_id(VictronComponent),
            cv.Optional(CONF_PRESET): cv.string,
            cv.Required(CONF_REGISTER): cv.hex_uint16_t,
            cv.Required(CONF_TYPE): cv.one_of(*NUMERIC_TYPES, lower=True),
            cv.Required(CONF_VALUE): cv.templatable(cv.int_),
            # Rate limited like NVM settings unless set to false
            cv.Optional(CONF_NVM, default=True): cv.boolean,
        }
    ),
    _validate_set_value,
)

GET_REGISTER_SCHEMA = cv.All(
    resolve_preset(register_only=True, readable=True),
    cv.Schema(
        {
            cv.GenerateID(): cv.use_id(VictronComponent),
            cv.Optional(CONF_PRESET): cv.string,
            cv.Required(CONF_REGISTER): cv.hex_uint16_t,
        }
    ),
)


# Both actions finish inside play(); the parameter exists in newer ESPHome versions only
_ACTION_ARGS = (
    {"synchronous": True}
    if "synchronous" in inspect.signature(automation.register_action).parameters
    else {}
)


@automation.register_action(
    "victron.set_register", SetRegisterAction, SET_REGISTER_SCHEMA, **_ACTION_ARGS
)
async def set_register_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await cg.register_parented(var, config[CONF_ID])
    cg.add(var.set_register(config[CONF_REGISTER]))
    cg.add(var.set_type(HEX_TYPES[config[CONF_TYPE]]))
    cg.add(var.set_nvm(config[CONF_NVM]))
    value = await cg.templatable(config[CONF_VALUE], args, cg.int64)
    cg.add(var.set_value(value))
    return var


@automation.register_action(
    "victron.get_register", GetRegisterAction, GET_REGISTER_SCHEMA, **_ACTION_ARGS
)
async def get_register_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await cg.register_parented(var, config[CONF_ID])
    cg.add(var.set_register(config[CONF_REGISTER]))
    return var
