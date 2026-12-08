import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv
from esphome.const import CONF_OPTIONS

from . import CONF_VICTRON_ID, VICTRON_COMPONENT_SCHEMA
from .common import victron_ns
from .hex_schema import (
    CONF_MASK,
    CONF_REGISTER,
    OPTIONS_SCHEMA,
    dispatch,
    final_validate_register_entity,
    raw_in_type,
    register_keys,
    resolve_preset,
    setup_binding,
    validate_mask,
)

try:
    from esphome.components.const import CONF_DEVICE_TYPE, CONF_SERIAL_NUMBER
except ImportError:  # ESPHome < 2026.11.0
    CONF_DEVICE_TYPE = "device_type"
    CONF_SERIAL_NUMBER = "serial_number"

DEPENDENCIES = ["victron"]

CODEOWNERS = ["@KinDR007"]

CONF_CHARGING_MODE = "charging_mode"
CONF_ERROR = "error"
CONF_WARNING = "warning"
CONF_TRACKING_MODE = "tracking_mode"
CONF_DEVICE_MODE = "device_mode"
CONF_FIRMWARE_VERSION = "firmware_version"
CONF_FIRMWARE_VERSION_24BIT = "firmware_version_24bit"
CONF_HARDWARE_REVISION = "hardware_revision"

CONF_ALARM_CONDITION_ACTIVE = "alarm_condition_active"
CONF_ALARM_REASON = "alarm_reason"
CONF_MODEL_DESCRIPTION = "model_description"
CONF_DC_MONITOR_MODE = "dc_monitor_mode"
CONF_OFF_REASON = "off_reason"

TEXT_SENSORS = [
    CONF_CHARGING_MODE,
    CONF_ERROR,
    CONF_WARNING,
    CONF_TRACKING_MODE,
    CONF_DEVICE_MODE,
    CONF_FIRMWARE_VERSION,
    CONF_FIRMWARE_VERSION_24BIT,
    CONF_DEVICE_TYPE,
    CONF_SERIAL_NUMBER,
    CONF_HARDWARE_REVISION,
    CONF_ALARM_CONDITION_ACTIVE,
    CONF_ALARM_REASON,
    CONF_MODEL_DESCRIPTION,
    CONF_DC_MONITOR_MODE,
    CONF_OFF_REASON,
]


TEXT_MODE_SCHEMA = VICTRON_COMPONENT_SCHEMA.extend(
    {
        cv.Optional(CONF_CHARGING_MODE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_ERROR): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_WARNING): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_TRACKING_MODE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_DEVICE_MODE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_FIRMWARE_VERSION): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_FIRMWARE_VERSION_24BIT): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_DEVICE_TYPE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_SERIAL_NUMBER): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_HARDWARE_REVISION): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_ALARM_CONDITION_ACTIVE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_ALARM_REASON): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_MODEL_DESCRIPTION): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_DC_MONITOR_MODE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_OFF_REASON): text_sensor.text_sensor_schema(),
    }
)

HexTextSensor = victron_ns.class_("HexTextSensor", text_sensor.TextSensor)

REGISTER_SCHEMA = cv.All(
    resolve_preset(scale=False, options=True, mask=True, readable=True),
    text_sensor.text_sensor_schema(HexTextSensor).extend(
        {
            **register_keys(),
            # Labels of enum values {raw: label}
            cv.Optional(CONF_OPTIONS): OPTIONS_SCHEMA,
            # Bits of the register that carry the options, the others are ignored
            cv.Optional(CONF_MASK): cv.hex_uint32_t,
        }
    ),
    raw_in_type,
    validate_mask,
)

CONFIG_SCHEMA = dispatch(REGISTER_SCHEMA, TEXT_MODE_SCHEMA)

FINAL_VALIDATE_SCHEMA = final_validate_register_entity


async def register_to_code(config):
    var = await text_sensor.new_text_sensor(config)
    for raw, label in config.get(CONF_OPTIONS, {}).items():
        cg.add(var.add_option(raw, label))
    if CONF_MASK in config:
        cg.add(var.set_mask(config[CONF_MASK]))
    await setup_binding(var, config)


def to_code(config):
    if CONF_REGISTER in config:
        yield register_to_code(config)
        return
    hub = yield cg.get_variable(config[CONF_VICTRON_ID])
    count = 0
    for key in TEXT_SENSORS:
        if key in config:
            count += 1
            conf = config[key]
            sens = yield text_sensor.new_text_sensor(conf)
            cg.add(getattr(hub, f"set_{key}_text_sensor")(sens))
    if count > 0:
        cg.add(hub.reserve_staged_texts(count))
