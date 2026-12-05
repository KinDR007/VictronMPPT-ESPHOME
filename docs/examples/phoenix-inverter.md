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

## HEX-mode

With [HEX-mode](../hex-mode.md) the ESP can switch the inverter and change its settings. Connect the ESP TX to the VE.Direct RX and add to the example:

```yaml
victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: inverter
    keepalive: 20s  # below the 24 s after which an inverter with hibernation stops answering

select:
  - platform: victron
    victron_id: victron0
    preset: device_mode
    name: "Inverter mode"

number:
  - platform: victron
    victron_id: victron0
    preset: ac_out_voltage_setpoint
    name: "AC output voltage"
    min_value: 220
    max_value: 240

button:
  - platform: victron
    victron_id: victron0
    preset: nvm_command
    value: 1
    name: "Save settings"
```

!!! warning "Save the settings"
    The Phoenix Inverter applies changed settings at once but forgets them at the next restart unless **Save settings** is pressed. `ac_out_voltage_setpoint` is write-only: the number shows a value only after it was set.

All Phoenix Inverter presets: [HEX presets](../hex-presets.md#inverter).

## Run it

```bash
esphome run phoenix-inverter-esp8266-example.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
