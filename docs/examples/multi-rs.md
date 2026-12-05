# Multi RS Solar

Multi RS Solar inverter/charger with integrated MPPT.

## What it shows

- AC output voltage and current, with a template sensor for AC output power
- Panel voltage and power, battery voltage and current
- Yields and maximum power today and yesterday
- Charging mode, device mode and error

## Configuration

Source: [`multi-rs-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/multi-rs-esp8266-example.yaml)

```yaml title="multi-rs-esp8266-example.yaml"
--8<-- "multi-rs-esp8266-example.yaml"
```

## Run it

```bash
esphome run multi-rs-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
