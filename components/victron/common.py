"""Names shared by the hub and its platforms."""

import esphome.codegen as cg
from esphome.components import uart

victron_ns = cg.esphome_ns.namespace("victron")
VictronComponent = victron_ns.class_("VictronComponent", uart.UARTDevice, cg.Component)

CONF_VICTRON_ID = "victron_id"
CONF_HEX = "hex"
CONF_DEVICE_FAMILY = "device_family"

PROTOCOL_TEXT = "text"
PROTOCOL_HEX = "hex"
