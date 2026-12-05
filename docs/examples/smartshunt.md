# Battery monitor (SmartShunt / BMV)

SmartShunt and BMV battery monitors.

## What it shows

- State of charge, consumed Ah, time to go, instantaneous power
- Main, auxiliary and midpoint voltage, battery temperature
- History: discharge depths, charge cycles, min/max voltages, alarm counters, charged and discharged energy
- Alarm, alarm reason and relay state
- Model, firmware, serial number and DC monitor mode

## Configuration

Source: [`smartshunt-esp8266-example.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartshunt-esp8266-example.yaml)

```yaml title="smartshunt-esp8266-example.yaml"
--8<-- "smartshunt-esp8266-example.yaml"
```

## Run it

```bash
esphome run smartshunt-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
