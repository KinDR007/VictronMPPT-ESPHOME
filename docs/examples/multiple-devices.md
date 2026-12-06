# Multiple devices

Two MPPT chargers on one ESP, each on its own UART bus, and an MPPT with a BMV in HEX-mode.

## What it shows

- Two UART buses: `uart_0` on D7, `uart_1` on D5
- Two hubs, `victron0` and `victron1`
- Every entity references its hub with `victron_id`

!!! tip
    The ESP8266 has only one full hardware UART for receiving, the second bus runs as software serial. Use an ESP32 for more than one device: it has additional hardware UARTs and more memory, see [Requirements](../installation.md#requirements).

## Configuration

Source: [`smartsolar-mppt-esp8266-example-multiple-uarts.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp8266-example-multiple-uarts.yaml)

```yaml title="smartsolar-mppt-esp8266-example-multiple-uarts.yaml"
--8<-- "smartsolar-mppt-esp8266-example-multiple-uarts.yaml"
```

## HEX-mode: MPPT and BMV on one ESP

Devices of different families on one ESP with [HEX-mode](../hex-mode.md): each device gets its own UART bus and hub with its own `device_family`. An ESP32 has enough hardware UARTs for both directions of two ports.

!!! danger "Isolate each port with its own ADUM1201"
    Do not connect the VE.Direct GND of both devices directly to the ESP. The GND of a BMV or SmartShunt is on the battery side of the shunt, the GND of an MPPT on the system side. Joined through the ESP they bypass the shunt: the battery monitor measures wrong values and current can flow through the ESP. Connect every VE.Direct port through its own [ADUM1201](../wiring.md#isolated-connection-recommended), with HEX-mode in both directions (TX and RX).

```yaml
uart:
  - id: uart_mppt
    tx_pin: GPIO17  # to MPPT VE.Direct RX
    rx_pin: GPIO16  # to MPPT VE.Direct TX
    baud_rate: 19200
    rx_buffer_size: 256
  - id: uart_bmv
    tx_pin: GPIO25  # to BMV VE.Direct RX
    rx_pin: GPIO26  # to BMV VE.Direct TX
    baud_rate: 19200
    rx_buffer_size: 256

victron:
  - id: mppt
    uart_id: uart_mppt
    protocol: hex
    hex:
      device_family: mppt
  - id: bmv
    uart_id: uart_bmv
    protocol: hex
    hex:
      device_family: bmv

sensor:
  # Text-mode values
  - platform: victron
    victron_id: mppt
    panel_power:
      name: "MPPT panel power"
  - platform: victron
    victron_id: bmv
    state_of_charge:
      name: "BMV state of charge"
  # Registers
  - platform: victron
    victron_id: mppt
    preset: charger_internal_temperature
    name: "MPPT temperature"
  - platform: victron
    victron_id: bmv
    preset: tail_current
    name: "BMV tail current"

number:
  - platform: victron
    victron_id: mppt
    preset: battery_maximum_current
    name: "MPPT max charge current"
    max_value: 15
  - platform: victron
    victron_id: bmv
    preset: battery_capacity
    name: "BMV battery capacity"
    max_value: 400
```

- Every entity needs `victron_id`. It also selects the preset family: `tail_current` is a different register on an MPPT and on a BMV, the hub `bmv` picks the BMV one.
- The `hex:` options apply per hub, e.g. a longer `update_interval` for the BMV. `min_write_interval` counts per device.
- On an ESP8266 the second bus is software serial, which is less reliable for traffic in both directions.

## Run it

```bash
esphome run smartsolar-mppt-esp8266-example-multiple-uarts.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
