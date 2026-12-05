# Solar charger, advanced

An MPPT configuration with unit conversions, template sensors and diagnostics.

## What it shows

- Yields converted from Wh to kWh with `filters: multiply: 0.001`
- Template sensors: voltage of a single cell of a 7-cell battery, battery charge estimate, PV power in percent of a 500 W array, average daily yield
- Wi-Fi signal in dBm and percent, uptime, IP address and SSID
- Restart switch and fallback hotspot

!!! note
    The template sensors use values of the author's setup (7 cells, 500 W array). Adjust them to your system.

## Configuration

Source: [`smartsolar-mppt-esp8266-example-advanced.yaml`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/smartsolar-mppt-esp8266-example-advanced.yaml)

```yaml title="smartsolar-mppt-esp8266-example-advanced.yaml"
--8<-- "smartsolar-mppt-esp8266-example-advanced.yaml"
```

## Run it

```bash
esphome run smartsolar-mppt-esp8266-example-advanced.yaml
```

See [Build & flash](../build-and-flash.md) for details and the [secrets](../installation.md#secrets) the example needs.
