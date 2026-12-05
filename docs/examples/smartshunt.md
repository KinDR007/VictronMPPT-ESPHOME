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

## HEX-mode

With [HEX-mode](../hex-mode.md) the ESP also reads values the SmartShunt / BMV does not send in Text-mode and changes its settings. Connect the ESP TX to the VE.Direct RX and add to the example:

```yaml
victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: bmv

sensor:
  - platform: victron
    victron_id: victron0
    preset: seconds_since_full_charge
    name: "Time since full charge"

number:
  - platform: victron
    victron_id: victron0
    preset: battery_capacity
    name: "Battery capacity"
    max_value: 400  # Ah, narrow to your battery bank

select:
  - platform: victron
    victron_id: victron0
    preset: relay_mode
    name: "Relay mode"
```

All BMV / SmartShunt presets: [HEX presets](../hex-presets.md#bmv).

## Run it

```bash
esphome run smartshunt-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
