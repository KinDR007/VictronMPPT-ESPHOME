# Blue Smart Charger

Blue Smart IP65 and IP22 chargers.

## What it shows

- Battery voltage and current
- Charging mode and error as numbers and text
- Device type, 24-bit firmware version, hardware revision and serial number

## Configuration

Source: [`bluesmart-charger-esp32-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/bluesmart-charger-esp32-example.yaml) · [`bluesmart-charger-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/bluesmart-charger-esp8266-example.yaml)

=== "ESP32"

    ```yaml title="bluesmart-charger-esp32-example.yaml"
    --8<-- "bluesmart-charger-esp32-example.yaml"
    ```

=== "ESP8266"

    ```yaml title="bluesmart-charger-esp8266-example.yaml"
    --8<-- "bluesmart-charger-esp8266-example.yaml"
    ```


## HEX-mode

[HEX-mode](../hex-mode.md) presets for Blue Smart chargers are derived from related products and not verified on a device. Start with read-only entities and check the values against VictronConnect before you add settings:

```yaml
victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: charger

sensor:
  - platform: victron
    victron_id: victron0
    preset: battery_absorption_voltage
    name: "Absorption voltage"

number:
  - platform: victron
    victron_id: victron0
    preset: battery_maximum_current
    name: "Max charge current"
    max_value: 8  # A, the rating of your charger
```

All charger presets: [HEX presets](../hex-presets.md#charger).

## Run it

```bash
esphome run bluesmart-charger-esp32-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
