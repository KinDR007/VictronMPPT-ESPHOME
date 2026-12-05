# Debug

Logs the raw VE.Direct traffic. Use it when a device does not work out of the box.

## What it shows

- Every received line is logged via the UART `debug` option
- Native API, so logs are available over Wi-Fi
- Basic text sensors to identify the device

!!! tip
    Attach the complete log when you [report an issue](../troubleshooting.md#reporting-an-issue).

## Configuration

Source: [`debug-esp32-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/debug-esp32-example.yaml) · [`debug-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/debug-esp8266-example.yaml)

=== "ESP32"

    ```yaml title="debug-esp32-example.yaml"
    --8<-- "debug-esp32-example.yaml"
    ```

=== "ESP8266"

    ```yaml title="debug-esp8266-example.yaml"
    --8<-- "debug-esp8266-example.yaml"
    ```


## Run it

```bash
esphome run debug-esp32-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
