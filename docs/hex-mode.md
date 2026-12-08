# HEX-mode (settings)

VE.Direct devices speak two protocols on the same port:

- **Text-mode**: the device sends its live values once per second. This is what the component reads by default.
- **HEX-mode**: the ESP asks the device for single registers and can change them. This gives values that Text-mode does not send (temperatures, limits, settings), and it lets Home Assistant change settings such as the maximum charge current or the charger mode.

With `protocol: hex` the component uses both: Text-mode values keep working, HEX-mode adds register entities.

!!! warning "Settings are stored in the device flash"
    Many settings are stored in non-volatile memory (NVM). Victron warns that continuous writing, for example from a control loop, wears out the flash. The component writes only when you change an entity or run an action, skips a write when the value is unchanged and writes each NVM register at most once per `min_write_interval`. Do not build automations that write settings every few seconds.

!!! note "Status"
    HEX-mode is tested with unit tests and against a simulated device. Reports from real devices are welcome: open an [issue](https://github.com/KinDR007/VictronMPPT-ESPHOME/issues) with the log at `VERBOSE` level.

## Text-mode or HEX-mode?

| | Text-mode (`protocol: text`) | HEX-mode (`protocol: hex`) |
| --- | --- | --- |
| Wiring | GND, device TX | GND, device TX **and** device RX |
| Data | Fields the device sends every second, see [Entities](entities.md) | Text-mode fields plus any register: settings, limits, temperatures, history |
| Change settings | No | Yes: `number`, `select`, `switch`, `button`, actions |
| Traffic from the ESP | None | A request per register and `update_interval`, a ping every `keepalive` |
| Configuration | Entity keys (`battery_voltage:`) | Entity keys plus register entities (`preset:` or `register:` + `type:`) |
| Board | ESP32 or ESP8266 | ESP32 recommended, see [Requirements](installation.md#requirements) |

Stay with Text-mode if you only want the live values. Switch to HEX-mode when you need a value Text-mode does not send or want to change settings from Home Assistant.

## Quick start

!!! tip "ESP32 recommended"

    HEX-mode keeps a request queue and an entity per register in memory. An ESP32 has four times the RAM of an ESP8266 and more hardware UARTs, see [Requirements](installation.md#requirements). The ESP32 [examples](examples/index.md) of every device family are a good start.

1. **Wire the TX line.** Connect the ESP TX pin to the RX pin (pin 2) of the VE.Direct port, see [Wiring](#wiring).
2. **Enable HEX-mode** on the hub and set the product family:

    ```yaml
    uart:
      id: uart_0
      tx_pin: D8  # to VE.Direct RX
      rx_pin: D7  # to VE.Direct TX
      baud_rate: 19200
      rx_buffer_size: 256

    victron:
      id: victron0
      uart_id: uart_0
      protocol: hex
      hex:
        device_family: mppt  # mppt, bmv, inverter, orion or charger
    ```

3. **Flash and check the log.** After the start the component logs the firmware and the product id:

    ```text
    [I][victron:...]: HEX firmware 1.56
    [I][victron:...]: HEX product id 0xA053 (SmartSolar MPPT 75|15)
    ```

    `No answer to HEX ping, retrying in 10 s` means the device does not hear the ESP: check the TX wire and `tx_pin`.

4. **Add a value Text-mode does not send.** Pick a preset of your family from the [HEX presets](hex-presets.md):

    ```yaml
    sensor:
      - platform: victron
        victron_id: victron0
        preset: charger_internal_temperature
        name: "Charger temperature"
    ```

5. **Add a setting.** Narrow the range to your system before you expose it:

    ```yaml
    number:
      - platform: victron
        victron_id: victron0
        preset: battery_maximum_current
        name: "Max charge current"
        max_value: 15
    ```

The complete configuration is the [HEX-mode example](examples/smartsolar-mppt-hex.md). Several devices on one ESP (e.g. MPPT and BMV): see [Multiple devices](examples/multiple-devices.md#hex-mode-mppt-and-bmv-on-one-esp).

## Wiring

HEX-mode needs the TX line: connect the ESP TX pin to the RX pin (pin 2) of the VE.Direct port, in addition to the device TX and GND. See [Wiring](wiring.md).

| VE.Direct pin | Purpose | ESP8266 | ESP32 |
| :-: | :-- | :-- | :-- |
| **1** | **GND** | GND | GND |
| **2** | **RX** | **D8** (TX) | **GPIO17** (TX) |
| **3** | **TX** | **D7** (RX) | **GPIO16** (RX) |
| 4 | 5V | not connected | not connected |

The port works with 3.3 V or 5 V depending on the product. Victron's own interfaces drive the RX line with the voltage of the device ([FAQ Q4](https://www.victronenergy.com/live/vedirect_protocol:faq#q4is_the_vedirect_interface_33_or_5v)). Whether a 5 V device reliably reads the 3.3 V of an ESP is not documented; a bidirectional level converter is the safe choice for 5 V devices. With an [ADUM1201](wiring.md#isolated-connection-recommended) both directions are isolated.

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
| `hex.update_interval` | time | `10s` | How often register entities are read, unless they set their own `update_interval`. At least 100 ms. |
| `hex.request_timeout` | time | `500ms` | Time to wait for an answer. Minimum `100ms`. |
| `hex.retries` | int | `2` | Repeats of a request without answer (0 to 5). After 3 failed requests in a row the device counts as offline; the component retries every 10 s. |
| `hex.keepalive` | time | `20s` | Sends a ping when nothing else was sent for this long. A Phoenix Inverter in Hibernate mode (`device_mode` 253, Smart models) hibernates when no VE.Direct message arrives for 24 s and then answers only after its next text frame (at least every 30 s). `0s` disables it. |
| `hex.min_write_interval` | time | `60s` | Minimum time between two writes of the same NVM register. Earlier writes are rejected with a warning. |
| `hex.device_family` | `mppt`, `bmv`, `inverter`, `orion`, `charger` | none | Selects the presets of this product family, see [Presets](#presets). |
| `on_hex_frame` | automation | | Runs for every HEX frame received, variable `frame` (`std::string`). For debugging. |
| `on_async` | automation | | Runs for every asynchronous message, variables `register_id` (`uint16_t`) and `value` (`std::vector<uint8_t>`, little endian). |

At startup the component pings the device, reads the product id and the firmware version and publishes them to the `device_type`, `firmware_version` and `firmware_version_24bit` text sensors if Text-mode has not filled them yet.

!!! note "Older firmware"
    Some older devices stop sending Text-mode data while they receive HEX requests and start again a few seconds later. If Text-mode values become irregular, increase `update_interval`, set `keepalive: 0s` or read those values through registers instead.

## How it works

### Frames

A HEX frame is a line of hexadecimal characters: `:`, a command nibble, the data, a checksum byte and a newline. Register ids and values are little endian: register `0xEDF0` is sent as `F0ED`, the value 150 (`0x0096`) as `9600`.

| Frame | Direction | Meaning |
| --- | --- | --- |
| `:154` | ESP → device | Ping |
| `:55641B9` | device → ESP | Ping answer: firmware 1.56 |
| `:451` | ESP → device | Product id |
| `:153A061` | device → ESP | Product id `0xA053` |
| `:7F0ED0071` | ESP → device | Get register `0xEDF0` |
| `:7F0ED009600DB` | device → ESP | Register `0xEDF0`, flags `00`, value 150 (15.0 A with scale 0.1) |
| `:8F0ED0064000C` | ESP → device | Set register `0xEDF0` to 100 (10.0 A); the device answers with the same frame |
| `:7AAED01B6` | device → ESP | Register `0xEDAA`, flags `01`: unknown register |
| `:A0102000345` | device → ESP | Asynchronous message: register `0x0201` (device state) is now 3 (bulk) |

The device keeps sending its Text-mode blocks; HEX frames may arrive in the middle of a block. The component separates both, so a HEX frame does not break the Text-mode block around it.

### Requests

- One request is on the line at a time. The answer is matched by command and register id; without answer within `request_timeout` the request is repeated `retries` times.
- Register entities are read one after the other, each when its `update_interval` has passed.
- A write is sent before the pending reads. The device answers a write with the new value, which updates all entities of that register.
- A register the device answers as unknown makes its entities unknown, and they are no longer read.

### Asynchronous messages

Some devices send changed values on their own: MPPT chargers with firmware 1.17 or newer send most registers on change as long as they received HEX frames in the last two minutes, which the polling and the keepalive ping ensure. The component passes them to the entities of that register and to the `on_async` trigger. Entities with `update_interval: never` are updated only by these messages and by write answers; after the device was offline they stay unknown until the next one.

### Offline device

After 3 failed requests in a row the device counts as offline: pending requests are dropped, writes are rejected (`Write to register 0x.... rejected: device offline`) and the component repeats the startup every 10 s. Register entities become unknown, so old values are not shown as current: sensors and numbers at once, binary sensors with ESPHome 2025.7.0 or newer; text sensors, selects and switches keep their last state. They get values again with the next answer. Text-mode values keep working as long as the device sends them.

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
| `preset` | string | Name of a [preset](hex-presets.md); fills `register`, `type`, `scale`, `offset`, `nvm`, the unit, enum options and number limits. Options you set yourself win. |
| `register` | hex | Register id, e.g. `0xEDF0`. Required without `preset`. |
| `type` | `un8`, `sn8`, `un16`, `sn16`, `un24`, `un32`, `sn32`, `string` | Register type from the Victron documents. Required without `preset`. `string` only for `text_sensor`. |
| `scale` | float | Value = raw value × scale + offset (`sensor`, `number`). Default 1, must not be 0. |
| `offset` | float | Added after scaling (`sensor`, `number`). Default 0. Presets of registers in Kelvin set `-273.15` and the unit °C. |
| `nvm` | boolean | The register is stored in device flash; writes are limited by `min_write_interval`. Default `false`, presets set it. |
| `update_interval` | time or `never` | Overrides `hex.update_interval`, at least 1 ms. `never`: only asynchronous messages and write confirmations update the entity. |

Values the documents mark as "not available" (`0xFFFF` for `un16`, `0x7FFF` for `sn16`, `0xFFFFFFFF` for `un32`, `0x7FFFFFFF` for `sn32`) are published as unknown. When the device answers that a register does not exist, the entity becomes unknown and is no longer read.

Presets also set a device class for V, A, W, °C and kWh (kWh sensors count as `total_increasing` for the energy dashboard) and the number of decimals from the scale.

### Raw and physical values

Registers hold integers. `scale` and `offset` convert them: a charge current register with `scale: 0.1` holds 150 for 15.0 A; a battery temperature register in Kelvin with `scale: 0.01` and `offset: -273.15` holds 29315 for 20.0 °C.

| Where | Unit |
| --- | --- |
| `sensor` state, `number` state, `min_value`, `max_value`, `step` | physical (15.0 A) |
| `victron.set_register` `value`, `button` `value`, `switch` `on_value` / `off_value` / `bitmask`, `select` and `text_sensor` `options` keys | raw (150) |

### Platform specific options

| Platform | Option | Description |
| --- | --- | --- |
| `text_sensor` | `options` | `{raw value: label}`; other values are shown as numbers. Presets of enum registers bring the labels. |
| `binary_sensor` | `bitmask` | On when any of these bits is set. Default: on for any non-zero value. |
| `number` | `min_value`, `max_value`, `step` | Range in physical units. Presets fill them from the register limits, or with the full range of the type when the documents give none; narrow them to your system (e.g. `max_value: 15`). Required for a register without preset. |
| `select` | `options` | `{raw value: label}`, required without preset. |
| `select`, `text_sensor` | `mask` | Bits of the register that carry the option. Other bits are ignored when reading and, by a select, kept as the device reports them when writing. Set by the preset `mppt/load_output_control` (`0x0F`: bit 7 is the lighting timer); set `mask` yourself to use other bits in `options`. A select has to read the register once before it can change it. |
| `sensor`, `number` | `available_all` | `true`: the raw value `0xFFFF` (`0x7FFF`, ...) is shown as a value instead of unknown. Set by presets whose documented value range includes it, e.g. `low_temperature_charge_current` (0xFFFF = 6553.5 A = use the maximum). |
| `switch` | `on_value`, `off_value` | Raw values written for on and off. Default `1` and `0`. |
| `switch` | `bitmask` | Instead of on/off values: sets or clears these bits and keeps the others. On when all bits are set. The register has to be read once before the switch can change it. |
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

Validation rejects register entities on a hub without `protocol: hex`, `number`, `select`, `switch` and `button` on read-only presets, raw values that do not fit the type, duplicate select labels and equal switch values.

## Write safety

- A write is sent only when you change an entity, press a button or run an action, never on its own.
- A value the register already has is not written (`Register 0x.... already has value ..., not written`): the last value read, or the last value of a write that is still waiting for its answer. Entities with `update_interval: never` always write, their value may be old. `victron.set_register` without an entity and buttons always write; `min_write_interval` still limits NVM writes.
- A write without answer or with an error (`Write to register 0x.... not confirmed`, or `Set of register 0x.... failed`) shows the last value read again and reads the register again: the device may have applied a write whose answer was lost. Later writes of the same register that are still queued are dropped (`Dropped 1 queued writes to register 0x....`), they started from the failed one.
- Several `switch` entities with `bitmask` on one register can be switched one after the other: each write starts from the value of the write before. On an NVM register `min_write_interval` applies to the whole register, so a second switch inside the interval is rejected.
- NVM registers are written at most once per `min_write_interval`. Every NVM write is logged at INFO level with a counter since boot (`Writing NVM register 0xEDF0 = 100 (NVM write #3 since boot)`); a write inside the interval is rejected with a warning and the entity shows its last value.
- Writes while the device is offline are rejected.
- The component never saves settings implicitly. Products that need an explicit save (Phoenix Inverter) get a `button`, see [Device notes](#device-notes).

`victron.set_register` counts as an NVM write unless `nvm: false` is set or the preset says otherwise.

## Presets

The preset list is generated from the register descriptions of the Victron HEX documents. Presets are grouped by product family:

| Family | Products | Source |
| --- | --- | --- |
| `mppt` | SmartSolar / BlueSolar MPPT | BlueSolar HEX protocol |
| `bmv` | BMV-70x, BMV-712, SmartShunt | BMV-7xx HEX protocol |
| `inverter` | Phoenix Inverter | Phoenix Inverter HEX protocol |
| `orion` | Orion XS | Orion XS HEX protocol |
| `charger` | Blue Smart IP22 / IP65 chargers | derived, not verified |

Every family has an ESP32 example configuration, see [Examples](examples/index.md).

A preset name that exists in several families with different registers needs the family: set `hex.device_family` on the hub or write `family/name`, e.g. `charger/battery_voltage`. A preset unknown in the configured family logs a warning during validation.

The [HEX presets](hex-presets.md) page lists for every family the **controls**: the writable presets grouped as switch, select, number and button, each with a description, range or options. Below them follows the full list with register id, type, scale, unit, access, NVM flag, raw range and enum labels. A register without preset works with `register:` and `type:`; the meaning of each register is described in the HEX protocol documents of Victron, see [Victron technical information](https://www.victronenergy.com/support-and-downloads/technical-information).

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

### Lambdas

The hub can be used from lambdas:

| Method | Description |
| --- | --- |
| `id(victron0).is_hex_online()` | `true` after a successful startup, `false` while the device does not answer. |
| `id(victron0).read_register(0xEDF0)` | Queues a read; the value reaches the entities of the register. |
| `id(victron0).write_register(0xEDF0, victron::hex::Type::UN16, 100, true)` | Queues a write of the raw value 100; the last argument marks an NVM register. Returns `false` when the write is rejected. |

```yaml
interval:
  - interval: 1min
    then:
      - if:
          condition:
            lambda: return !id(victron0).is_hex_online();
          then:
            - logger.log: "Victron device does not answer HEX requests"
```

## Home Assistant

Register entities appear on the device page like the Text-mode entities. A `number` shows a box (or a slider with `mode: slider`), a `select` a drop-down, a `switch` a toggle and a `button` a button. The new state is shown after the device confirmed the write.

Settings are meant for occasional changes by hand or by automations with rare triggers, e.g. a lower charge current at night:

```yaml title="Home Assistant automation"
alias: Lower MPPT charge current at night
triggers:
  - trigger: sun
    event: sunset
actions:
  - action: number.set_value
    target:
      entity_id: number.victron_mppt_hex_max_charge_current
    data:
      value: 5
```

Do not drive a setting from a fast changing value (power, SOC) without a long delay: every change of an NVM setting is a flash write in the device. The component rejects writes inside `min_write_interval`, it does not queue them.

## Device notes

| Family | Notes |
| --- | --- |
| `mppt` | `device_mode` switches the charger on (1) or off (4). Firmware older than 1.42 also needs bit 1 of `remote_control_used` set after every power-up before `device_mode` works; the bit can only be set and is cleared at restart. The component does not set it on its own: use a `button` with `register: 0x0202`, `type: un32`, `value: 2`. `load_output_control` (models with load output) takes 0 (off), 1 (automatic, default), 2 and 3 (alternative levels), 4 (on, without discharge guard), 5 to 7 (user levels, AES). |
| `bmv` | Most BMV / SmartShunt settings are NVM registers. The voltage and starter voltage alarm and relay levels (registers 0x0320 to 0x0327 and 0x0350 to 0x0357) are read-only for now: the BMV document gives a step of 0.1 V, the VE.Can register list sn16 in 0.01 V, so a write could be 10x off. Check a level you set in VictronConnect against the value shown here and report it in an issue. The temperature alarm and relay levels accept the raw value 0 (disabled) or 17400 to 37200 (174 to 372 K); a `number` covers only the range and shows a disabled level as −273.15 °C, write 0 with `victron.set_register` to disable.  `synchronize`, `clear_history`, `zero_current` and `restore_defaults` are write-only commands; the VE.Can register list gives the first three without payload, the presets send one byte (`un8`) since the BMV document does not say. Verify on your device before relying on them. |
| `inverter` | Settings live in RAM until `nvm_command` is written, also the read value of a setting can be one that is lost at the next restart. Only `nvm_command` is an NVM register for the write rate limit, because it writes the flash: add a `button` with `preset: inverter/nvm_command` and `value: 1` and press it after changing settings. The Phoenix document marks most settings "W" (write); the presets read them as well. A device that rejects the read (unknown id / not supported) stops the polling of that register, the entity then shows its value only after a write. Keep `keepalive` below 24 s for an inverter in Hibernate mode. |
| `orion` | Orion XS reports its firmware as 24-bit version (`firmware_version_24bit`). Several settings have no range in the documents: set `min_value` and `max_value` of a `number` yourself. |
| `charger` | Derived from related products and not verified on a device. Read a register before you write it. |

## Limitations

- Numeric registers only can be written; string registers (e.g. the BMV description) are read-only.
- No firmware update and no device restart over HEX-mode.
- VE.Direct only: no VE.Can, no VE.Smart networking, no Bluetooth.
- The request queue holds 8 requests. Writes that do not fit are rejected (`request queue full`); this happens only with many actions at once.

## Debugging

- `logger: level: VERBOSE` logs every HEX frame sent (`HEX TX`) and received (`HEX RX`):

    ```text
    [V][victron:...]: HEX TX :7F0ED0071
    [V][victron:...]: HEX RX :7F0ED009600DB
    ```

- Writes to NVM registers are logged at INFO with a running counter.
- `Get of register 0x.... failed: flags 0x01 unknown id` and `Register 0x.... is not supported by the device, polling stopped`: the register does not exist on this product or firmware.
- `Set of register 0x.... failed: flags 0x04 parameter error`: the device rejected the value, e.g. outside its range.
- `on_hex_frame` passes every received frame to an automation, e.g. to log it at a higher level:

    ```yaml
    victron:
      id: victron0
      uart_id: uart_0
      protocol: hex
      on_hex_frame:
        - logger.log:
            format: "HEX %s"
            args: [frame.c_str()]
    ```

See also [Troubleshooting](troubleshooting.md).
