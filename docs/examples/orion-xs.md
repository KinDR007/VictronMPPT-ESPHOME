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


## Run it

```bash
esphome run orion-xs-esp32-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
