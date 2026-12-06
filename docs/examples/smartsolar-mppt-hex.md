# Solar charger, HEX-mode

SmartSolar MPPT with Text-mode values plus registers and settings over [HEX-mode](../hex-mode.md).

## What it shows

- Text-mode values next to HEX-mode (`protocol: hex`)
- Register sensors from presets
- Device state as text, updated by asynchronous messages only
- "No input power" bit of the off reason as binary sensor
- Charge current and voltages (number), charger mode and load output mode (select), adaptive absorption (switch)
- Buttons that start and stop a manual equalisation
- `min_write_interval` for settings stored in the device flash
- [Web interface](../web-ui.md) with the files from `web/` (`js_include`, `css_include`) and the device family in `comment`

The TX line must be connected, see [Wiring](../hex-mode.md#wiring). All controls of this device: [HEX presets](../hex-presets.md#mppt).

The charge voltages are accepted only with battery type **User defined** (`battery_type` 255).

## Configuration

=== "ESP32 (recommended)"

    Source: [`smartsolar-mppt-esp32-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp32-example-hex.yaml)

    ```yaml title="smartsolar-mppt-esp32-example-hex.yaml"
    --8<-- "smartsolar-mppt-esp32-example-hex.yaml"
    ```

=== "ESP8266"

    A smaller configuration for an existing ESP8266, see [Requirements](../installation.md#requirements) for its limits. It also shows a register without preset and a `switch` with custom values.

    Source: [`smartsolar-mppt-esp8266-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp8266-example-hex.yaml)

    ```yaml title="smartsolar-mppt-esp8266-example-hex.yaml"
    --8<-- "smartsolar-mppt-esp8266-example-hex.yaml"
    ```

## Run it

```bash
esphome run smartsolar-mppt-esp32-example-hex.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
