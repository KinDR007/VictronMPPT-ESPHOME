# Orion XS DC-DC

Orion XS DC-DC charger.

## What it shows

- DC input voltage, current and power
- Output (battery) voltage, current and power
- Charging mode, off reason and error as numbers and text
- Device type, 24-bit firmware version and serial number

## Configuration

Source: [`orion-xs-esp32-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/orion-xs-esp32-example.yaml) · [`orion-xs-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/orion-xs-esp8266-example.yaml)

=== "ESP32"

    ```yaml title="orion-xs-esp32-example.yaml"
    --8<-- "orion-xs-esp32-example.yaml"
    ```

=== "ESP8266"

    ```yaml title="orion-xs-esp8266-example.yaml"
    --8<-- "orion-xs-esp8266-example.yaml"
    ```


## HEX-mode

With [HEX-mode](../hex-mode.md) the ESP reads further values of the Orion XS and changes its settings. Connect the ESP TX to the VE.Direct RX and add to the example:

```yaml
victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: orion

sensor:
  - platform: victron
    victron_id: victron0
    preset: input_voltage
    name: "Input voltage"

text_sensor:
  - platform: victron
    victron_id: victron0
    preset: device_state
    name: "Charger state"

select:
  - platform: victron
    victron_id: victron0
    preset: device_mode
    name: "Orion mode"

number:
  - platform: victron
    victron_id: victron0
    preset: battery_maximum_current
    name: "Max charge current"
    min_value: 0  # the Victron document gives no range
    max_value: 50
    step: 1
```

All Orion XS presets: [HEX presets](../hex-presets.md#orion).

## Run it

```bash
esphome run orion-xs-esp32-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
