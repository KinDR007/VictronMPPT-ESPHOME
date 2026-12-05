# Solar charger, HEX-mode

SmartSolar MPPT with Text-mode values plus registers and settings over [HEX-mode](../hex-mode.md).

## What it shows

- Text-mode values next to HEX-mode (`protocol: hex`)
- Register sensors from presets and one without preset
- Device state as text, updated by asynchronous messages only
- "No input power" bit of the off reason as binary sensor
- Maximum charge current (number), charger mode (select), load output (switch) and a button
- `min_write_interval` for settings stored in the device flash

The TX line must be connected, see [Wiring](../hex-mode.md#wiring).

## Configuration

Source: [`smartsolar-mppt-esp8266-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp8266-example-hex.yaml)

```yaml title="smartsolar-mppt-esp8266-example-hex.yaml"
--8<-- "smartsolar-mppt-esp8266-example-hex.yaml"
```

## Run it

```bash
esphome run smartsolar-mppt-esp8266-example-hex.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
