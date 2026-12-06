# Battery monitor, HEX-mode

SmartShunt or BMV-712 with Text-mode values plus settings over [HEX-mode](../hex-mode.md).

## What it shows

- Text-mode values next to HEX-mode (`protocol: hex`)
- A register sensor that is not sent in Text-mode (current in high resolution)
- Battery settings as numbers: capacity, charged voltage, tail current, discharge floor, alarm level
- Relay mode (select), relay and alarm buzzer (switch)
- Settings as `entity_category: config`, so Home Assistant shows them apart from the measurements
- [Web interface](../web-ui.md) with the files from `web/` (`js_include`, `css_include`) and the device family in `comment`

The TX line must be connected, see [Wiring](../hex-mode.md#wiring). All controls of this device: [HEX presets](../hex-presets.md#bmv).

!!! note "Commands"

    The commands `synchronize`, `zero_current`, `clear_history` and `restore_defaults` exist as presets, but the Victron document does not give the value to write and they are not tested on a device. They are left out of the example.

## Configuration

Source: [`smartshunt-esp32-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartshunt-esp32-example-hex.yaml)

```yaml title="smartshunt-esp32-example-hex.yaml"
--8<-- "smartshunt-esp32-example-hex.yaml"
```

## Run it

```bash
esphome run smartshunt-esp32-example-hex.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
