# HEX-mode (settings)

VE.Direct devices speak two protocols on the same port:

- **Text-mode**: the device sends its live values once per second. This is what the component reads by default.
- **HEX-mode**: the ESP asks the device for single registers and can change them. This gives values that Text-mode does not send (temperatures, limits, settings), and it lets Home Assistant change settings such as the maximum charge current or the charger mode.

With `protocol: hex` the component uses both: Text-mode values keep working, HEX-mode adds register entities.

!!! warning "Settings are stored in the device flash"
    Many settings are stored in non-volatile memory (NVM). Victron warns that continuous writing, for example from a control loop, wears out the flash. The component writes only when you change an entity or run an action, skips a write when the value is unchanged and writes each NVM register at most once per `min_write_interval`. Do not build automations that write settings every few seconds.

## Wiring

HEX-mode needs the TX line: connect the ESP TX pin to the RX pin (pin 2) of the VE.Direct port, in addition to the device TX and GND. See [Wiring](wiring.md).

The port works with 3.3 V or 5 V depending on the product. Victron's own interfaces drive the RX line with the voltage of the device ([FAQ Q4](https://www.victronenergy.com/live/vedirect_protocol:faq#q4is_the_vedirect_interface_33_or_5v)). Whether a 5 V device reliably reads the 3.3 V of an ESP is not documented; a bidirectional level converter is the safe choice for 5 V devices.

## Hub

```yaml
uart:
  id: uart_0
  tx_pin: D8  # to VE.Direct RX
  rx_pin: D7  # to VE.Direct TX
  baud_rate: 19200

victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: mppt
    update_interval: 10s
```

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `protocol` | `text` or `hex` | `text` | `hex` enables requests to the device. Needs `tx_pin`. |
| `hex.update_interval` | time | `10s` | How often register entities are read, unless they set their own `update_interval`. |
| `hex.request_timeout` | time | `500ms` | Time to wait for an answer. |
| `hex.retries` | int | `2` | Repeats of a request without answer. After 3 failed requests in a row the device counts as offline; the component retries every 10 s. |
| `hex.keepalive` | time | `20s` | Sends a ping when nothing else was sent for this long. Phoenix Inverters with hibernation stop talking after 24 s without traffic. `0s` disables it. |
| `hex.min_write_interval` | time | `60s` | Minimum time between two writes of the same NVM register. Earlier writes are rejected with a warning. |
| `hex.device_family` | `mppt`, `bmv`, `inverter`, `orion`, `charger` | none | Selects the presets of this product family, see [Presets](#presets). |
| `on_hex_frame` | automation | | Runs for every HEX frame received, variable `frame` (`std::string`). For debugging. |
| `on_async` | automation | | Runs for every asynchronous message, variables `register_id` (`uint16_t`) and `value` (`std::vector<uint8_t>`, little endian). |

At startup the component pings the device, reads the product id and the firmware version and publishes them to the `device_type`, `firmware_version` and `firmware_version_24bit` text sensors if Text-mode has not filled them yet.

!!! note "Older firmware"
    Some older devices stop sending Text-mode data while they receive HEX requests and start again a few seconds later. If Text-mode values become irregular, increase `update_interval`, set `keepalive: 0s` or read those values through registers instead.

## Register entities

The platforms `sensor`, `text_sensor` and `binary_sensor` take a register instead of a Text-mode key. The new platforms `number`, `select`, `switch` and `button` change registers.

```yaml
sensor:
  - platform: victron
    victron_id: victron0
    preset: charger_internal_temperature   # from the preset list
    name: "Charger temperature"
  - platform: victron
    victron_id: victron0
    register: 0xEDDF                       # without preset
    type: un16
    scale: 0.1
    unit_of_measurement: A
    name: "Charger maximum current"
    update_interval: 1h
```

Options of all register entities:

| Option | Type | Description |
| --- | --- | --- |
| `preset` | string | Name of a preset; fills `register`, `type`, `scale`, `nvm`, the unit, enum options and number limits. Options you set yourself win. |
| `register` | hex | Register id, e.g. `0xEDF0`. Required without `preset`. |
| `type` | `un8`, `sn8`, `un16`, `sn16`, `un24`, `un32`, `sn32`, `string` | Register type from the Victron documents. Required without `preset`. `string` only for `text_sensor`. |
| `scale` | float | Value = raw value × scale (`sensor`, `number`). Default 1. |
| `nvm` | boolean | The register is stored in device flash; writes are limited by `min_write_interval`. Default `false`, presets set it. |
| `update_interval` | time or `never` | Overrides `hex.update_interval`. `never`: only asynchronous messages and write confirmations update the entity. |

Values the documents mark as "not available" (`0xFFFF` for `un16`, `0x7FFF` for `sn16`, `0xFFFFFFFF` for `un32`, `0x7FFFFFFF` for `sn32`) are published as unknown. When the device answers that a register does not exist, the entity becomes unknown and is no longer read.

### Platform specific options

| Platform | Option | Description |
| --- | --- | --- |
| `text_sensor` | `options` | `{raw value: label}`; other values are shown as numbers. Presets of enum registers bring the labels. |
| `binary_sensor` | `bitmask` | On when any of these bits is set. Default: on for any non-zero value. |
| `number` | `min_value`, `max_value`, `step` | Range in physical units. Presets fill them from the register limits; narrow them to your system (e.g. `max_value: 15`). |
| `select` | `options` | `{raw value: label}`, required without preset. |
| `switch` | `on_value`, `off_value` | Raw values written for on and off. Default `1` and `0`. |
| `switch` | `bitmask` | Instead of on/off values: sets or clears these bits and keeps the others. On when all bits are set. |
| `button` | `value` | Raw value written on every press (also when it equals the current value). |

A number, select or switch shows the new state only after the device confirmed the write. A rejected write shows the previous value again and logs the reason.

```yaml
number:
  - platform: victron
    preset: battery_maximum_current
    name: "Max charge current"
    max_value: 15

select:
  - platform: victron
    preset: device_mode
    name: "Charger mode"

button:
  - platform: victron
    preset: inverter/nvm_command
    value: 1
    name: "Save settings"   # Phoenix Inverter: settings are lost at restart without it
```

## Presets

The preset list is generated from the register descriptions of the Victron HEX documents (`components/victron/hex_registers.py`). Presets are grouped by product family:

| Family | Products | Source |
| --- | --- | --- |
| `mppt` | SmartSolar / BlueSolar MPPT | BlueSolar HEX protocol |
| `bmv` | BMV-70x, BMV-712, SmartShunt | BMV-7xx HEX protocol |
| `inverter` | Phoenix Inverter | Phoenix Inverter HEX protocol |
| `orion` | Orion XS | Orion XS HEX protocol |
| `charger` | Blue Smart / Phoenix Smart chargers | derived, not verified |

A preset name that exists in several families with different registers needs the family: set `hex.device_family` on the hub or write `family/name`, e.g. `charger/battery_voltage`. All presets with register id, type, scale, unit and enum labels are listed in [`components/victron/hex_registers.py`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/components/victron/hex_registers.py). The meaning of each register is described in the HEX protocol documents of Victron, see [Victron technical information](https://www.victronenergy.com/support-and-downloads/technical-information).

## Actions

```yaml
api:
  actions:
    - action: set_max_current
      variables:
        deciamps: int
      then:
        - victron.set_register:
            id: victron0
            preset: battery_maximum_current   # or register + type
            value: !lambda return deciamps;   # raw value
    - action: read_model
      then:
        - victron.get_register:
            id: victron0
            register: 0x010B
```

`victron.set_register` writes a raw value (before scaling). It counts as an NVM write unless `nvm: false` is set or the preset says otherwise. `victron.get_register` reads a register; the value goes to the entities of that register and to the `on_hex_frame` trigger.

## Debugging

- `logger: level: VERBOSE` logs every HEX frame sent (`HEX TX`) and received (`HEX RX`).
- Writes to NVM registers are logged at INFO with a running counter.
- `on_hex_frame` passes every received frame to an automation, e.g. to log it at a higher level.
