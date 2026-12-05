# Phoenix Inverter

Phoenix inverters with VE.Direct port.

## What it shows

- AC output voltage, current and apparent power
- Battery voltage and current
- Device mode, warning, alarm reason and off reason as numbers and text
- Relay state

## Configuration

Source: [`phoenix-inverter-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/phoenix-inverter-esp8266-example.yaml)

```yaml title="phoenix-inverter-esp8266-example.yaml"
--8<-- "phoenix-inverter-esp8266-example.yaml"
```

## Run it

```bash
esphome run phoenix-inverter-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
