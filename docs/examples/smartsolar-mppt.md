# Solar charger (MPPT)

SmartSolar and BlueSolar MPPT charge controllers.

## What it shows

- Panel voltage and power, battery voltage and current, load current
- Yield today, yesterday and total, maximum power today and yesterday
- Charging mode, tracking mode, error and off reason as numbers and text
- Load output state as binary sensor
- `throttle: 10s` to publish every 10 seconds

## Configuration

Source: [`smartsolar-mppt-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp8266-example.yaml)

```yaml title="smartsolar-mppt-esp8266-example.yaml"
--8<-- "smartsolar-mppt-esp8266-example.yaml"
```

## HEX-mode

To read further registers and change settings such as the maximum charge current, see the [HEX-mode example](smartsolar-mppt-hex.md).

## Run it

```bash
esphome run smartsolar-mppt-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
