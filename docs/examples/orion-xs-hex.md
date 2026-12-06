# Orion XS, HEX-mode

Orion XS DC-DC charger with Text-mode values plus settings over [HEX-mode](../hex-mode.md).

## What it shows

- Text-mode values next to HEX-mode (`protocol: hex`)
- Charger mode and device function charger or power supply (select)
- Maximum charge current and the engine detection voltages (number)
- Adaptive absorption (switch)
- [Web interface](../web-ui.md) with the files from `web/` (`js_include`, `css_include`) and the device family in `comment`

The TX line must be connected, see [Wiring](../hex-mode.md#wiring). All controls of this device: [HEX presets](../hex-presets.md#orion).

## Configuration

Source: [`orion-xs-esp32-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/orion-xs-esp32-example-hex.yaml)

```yaml title="orion-xs-esp32-example-hex.yaml"
--8<-- "orion-xs-esp32-example-hex.yaml"
```

## Run it

```bash
esphome run orion-xs-esp32-example-hex.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
