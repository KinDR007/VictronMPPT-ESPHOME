# Multiple devices

Two MPPT chargers on one ESP, each on its own UART bus.

## What it shows

- Two UART buses: `uart_0` on D7, `uart_1` on D5
- Two hubs, `victron0` and `victron1`
- Every entity references its hub with `victron_id`

!!! tip
    The ESP8266 has only one full hardware UART for receiving, the second bus runs as software serial. For more than two devices prefer an ESP32 with its additional hardware UARTs.

## Configuration

Source: [`smartsolar-mppt-esp8266-example-multiple-uarts.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp8266-example-multiple-uarts.yaml)

```yaml title="smartsolar-mppt-esp8266-example-multiple-uarts.yaml"
--8<-- "smartsolar-mppt-esp8266-example-multiple-uarts.yaml"
```

## Run it

```bash
esphome run smartsolar-mppt-esp8266-example-multiple-uarts.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
