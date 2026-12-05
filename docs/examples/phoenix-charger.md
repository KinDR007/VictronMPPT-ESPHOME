# Phoenix Charger

Phoenix Smart chargers with up to three outputs.

## What it shows

- Voltage and current of all three outputs (`battery_voltage`, `_2`, `_3`)
- Charging mode, device mode and error as numbers and text
- Relay state, device type and serial number

## Configuration

Source: [`phoenix-charger-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/phoenix-charger-esp8266-example.yaml)

```yaml title="phoenix-charger-esp8266-example.yaml"
--8<-- "phoenix-charger-esp8266-example.yaml"
```

## Run it

```bash
esphome run phoenix-charger-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
