# Blue Smart Charger, HEX-mode

Blue Smart IP22 / IP65 charger with Text-mode values plus settings over [HEX-mode](../hex-mode.md).

## What it shows

- Text-mode values next to HEX-mode (`protocol: hex`)
- A register sensor read once an hour
- Maximum charge current (number)
- [Web interface](../web-ui.md) with the files from `web/` (`js_include`, `css_include`) and the device family in `comment`

The TX line must be connected, see [Wiring](../hex-mode.md#wiring). All controls of this device: [HEX presets](../hex-presets.md#charger).

!!! warning "Not verified"

    The charger presets are derived from other Victron documents and frames of a real IP22, there is no HEX document for these chargers. Check every setting on the device before you rely on it.

## Configuration

Source: [`bluesmart-charger-esp32-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/bluesmart-charger-esp32-example-hex.yaml)

```yaml title="bluesmart-charger-esp32-example-hex.yaml"
--8<-- "bluesmart-charger-esp32-example-hex.yaml"
```

## Run it

```bash
esphome run bluesmart-charger-esp32-example-hex.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
