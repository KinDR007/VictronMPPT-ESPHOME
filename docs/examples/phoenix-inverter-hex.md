# Phoenix Inverter, HEX-mode

Phoenix Inverter with Text-mode values plus settings over [HEX-mode](../hex-mode.md).

## What it shows

- Text-mode values next to HEX-mode (`protocol: hex`)
- `keepalive` below 24 s, so an inverter with hibernation keeps answering
- Inverter mode and relay mode (select), relay (switch)
- A write-only setting (low battery shutdown) with explicit limits
- A button that saves the settings (`nvm_command` 1)
- [Web interface](../web-ui.md) with the files from `web/` (`js_include`, `css_include`) and the device family in `comment`

The TX line must be connected, see [Wiring](../hex-mode.md#wiring). All controls of this device: [HEX presets](../hex-presets.md#inverter).

!!! warning "Save the settings"

    The inverter keeps changed settings only after a save. Press **Save settings** after changing them, otherwise they are lost on the next restart. Most settings are write-only: the entity shows the last written value and is unknown after the ESP restarts.

## Configuration

Source: [`phoenix-inverter-esp32-example-hex.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/phoenix-inverter-esp32-example-hex.yaml)

```yaml title="phoenix-inverter-esp32-example-hex.yaml"
--8<-- "phoenix-inverter-esp32-example-hex.yaml"
```

## Run it

```bash
esphome run phoenix-inverter-esp32-example-hex.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
