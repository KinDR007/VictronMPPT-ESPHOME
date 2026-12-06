# Configuration

## UART bus

The VE.Direct port sends at **19200 baud**. The component checks this and requires an `rx_pin`, and a `tx_pin` with `protocol: hex`.

```yaml
uart:
  id: uart_0
  tx_pin: D8  # Text-mode: not connected. HEX-mode: to VE.Direct RX
  rx_pin: D7
  baud_rate: 19200
  rx_buffer_size: 256
```

## Hub (`victron:`)

```yaml
victron:
  id: victron0
  uart_id: uart_0
  throttle: 10s
  validate_checksum: true
```

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | ID | generated | ID of the hub, referenced by `victron_id` in the entities. |
| `uart_id` | ID | the only UART | UART bus the device is connected to. Optional with a single UART. |
| `throttle` | time | `1s` | Publish each block type at most once per interval, see [Throttle](#throttle). |
| `validate_checksum` | boolean | `true` | Drop blocks with a checksum mismatch, see [Checksum validation](#checksum-validation). |
| `timeout` | time | `120s` | Set the sensors to unknown when the device sends no valid block for this long, see [Timeout](#timeout). `0s` disables it. |
| `protocol` | `text` or `hex` | `text` | `hex` also reads and writes registers, see [HEX-mode](hex-mode.md). |
| `hex` | mapping | | Options of HEX-mode, see [HEX-mode](hex-mode.md#hub). |

Requires ESPHome 2024.6.0 or higher; older versions are rejected during validation.

## Entities

Entities are grouped by platform. `victron_id` is optional if there is only one hub.

```yaml
sensor:
  - platform: victron
    victron_id: victron0
    battery_voltage:
      name: "Battery voltage"

binary_sensor:
  - platform: victron
    victron_id: victron0
    load_state:
      name: "Load state"

text_sensor:
  - platform: victron
    victron_id: victron0
    charging_mode:
      name: "Charging mode"
```

The complete list is on the [Entities](entities.md) page. With `protocol: hex` these platforms also take registers, and `number`, `select`, `switch` and `button` change device settings, see [HEX-mode](hex-mode.md#register-entities).

## Throttle

The victron device sends its data once per second. Devices with many fields (e.g. BMV-70x/712, SmartShunt) split it into several blocks, each with its own checksum. To reduce the update interval of the ESPHome entities please use the `throttle` parameter to discard whole blocks:

- Each block type (identified by its first field) is published at most once per interval, so all values of the device are updated once per interval.
- The first block of each type after boot is published immediately.
- The interval is rounded to the nearest second (halves are rounded up). `throttle: 2s` and `throttle: 1500ms` publish every second block of a type, `throttle: 1s` (default) every block.
- Blocks dropped because of a checksum error do not count, the next valid block of that type is published.

!!! tip
    To throttle single entities, use the [sensor filters](https://esphome.io/components/sensor/#sensor-filters) of ESPHome instead (e.g. `throttle` or `throttle_average`).

## Checksum validation

Every block sent by the victron device ends with a checksum. By default (`validate_checksum: true`) a block with a checksum mismatch is dropped and none of its values are published. Set `validate_checksum: false` to publish the values as they arrive, even from a corrupted block; a warning is logged for every block with a checksum error.

## Timeout

When the device stops sending, e.g. a Phoenix Inverter that is switched off or a removed cable, the sensors would keep their last values. After `timeout` (default `120s`) without a valid block the component logs `No valid block for 120 s, sensors set to unknown` and sets the Text-mode sensors and binary sensors to unknown. The next valid block publishes current values again.

- Throttled blocks count as valid: a `throttle` longer than `timeout` does not make the sensors unknown.
- Blocks dropped because of a checksum error do not count.
- Binary sensors become unknown with ESPHome 2025.7.0 or newer; older versions keep their last state. ESPHome 2025.11.0 to 2025.11.4 do not pass the unknown state of binary sensors to Home Assistant.
- Text sensors keep their last state: ESPHome has no way to make them unknown.
- Register entities of [HEX-mode](hex-mode.md) are not affected; they become unknown when the device stops answering HEX requests, see [Offline device](hex-mode.md#offline-device).

!!! note "Binary sensors and automations"
    Becoming unknown does not run `on_state`, `on_press` or `on_release`, and MQTT keeps the last value. When data returns, these automations and MQTT get the first value only with `trigger_on_initial_state: true` on the binary sensor; the native API always gets it.

```yaml
victron:
  id: victron0
  uart_id: uart_0
  timeout: 5min  # or 0s to keep the last values
```

## Multiple devices

The hub supports multiple instances. Give each one its own UART bus and ID, and reference it with `victron_id`. See the [multiple devices example](examples/multiple-devices.md), also for [HEX-mode with an MPPT and a BMV](examples/multiple-devices.md#hex-mode-mppt-and-bmv-on-one-esp).
