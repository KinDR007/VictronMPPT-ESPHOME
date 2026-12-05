# Installation

The component is installed with the [ESPHome external components feature](https://esphome.io/components/external_components.html). Nothing has to be copied into your ESPHome installation.

## Requirements

- [ESPHome 2024.6.0 or higher](https://github.com/esphome/esphome/releases)
- Generic ESP32, ESP8266, BK72xx or RP2040 board
- A wired [VE.Direct connection](wiring.md)

## Minimal configuration

Add the external component, a UART bus, the `victron` hub and the entities you want:

```yaml
external_components:
  - source: github://KinDR007/VictronMPPT-ESPHOME@main

uart:
  id: uart_0
  tx_pin: D8  # Text-mode: not connected. HEX-mode: to VE.Direct RX
  rx_pin: D7
  baud_rate: 19200
  rx_buffer_size: 256

victron:
  id: victron0
  uart_id: uart_0

sensor:
  - platform: victron
    victron_id: victron0
    panel_voltage:
      name: "Panel voltage"
    battery_voltage:
      name: "Battery voltage"
    battery_current:
      name: "Battery current"
```

The `uart_id` and `victron_id` are optional if you use a single UART / victron device. All entities are optional, see [Entities](entities.md) for the full list and [Configuration](configuration.md) for the hub options.

## Reading registers and changing settings

The minimal configuration only reads the values the device sends (Text-mode). To read further registers and change settings, connect the ESP TX to the VE.Direct RX and enable HEX-mode on the hub:

```yaml
victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: mppt  # mppt, bmv, inverter, orion or charger
```

See [HEX-mode](hex-mode.md#quick-start) for the next steps and the [HEX-mode example](examples/smartsolar-mppt-hex.md) for a complete configuration.

!!! tip "Pin a version"
    `@main` always follows the latest development state. To keep a build reproducible, reference a tag or a commit instead, e.g. `github://KinDR007/VictronMPPT-ESPHOME@<commit>`.

## Home Assistant or MQTT

The examples publish via MQTT. If you use Home Assistant, replace the `mqtt` section with the native API, which has [many advantages over MQTT](https://esphome.io/components/api.html#advantages-over-mqtt):

=== "Home Assistant (native API)"

    ```yaml
    api:
    ```

=== "MQTT"

    ```yaml
    mqtt:
      broker: !secret mqtt_host
      username: !secret mqtt_username
      password: !secret mqtt_password
      id: mqtt_client
    ```

## Secrets

The examples read credentials from a `secrets.yaml` next to the configuration:

```yaml title="secrets.yaml"
wifi_ssid: MY_WIFI_SSID
wifi_password: MY_WIFI_PASSWORD

mqtt_host: MY_MQTT_HOST
mqtt_username: MY_MQTT_USERNAME
mqtt_password: MY_MQTT_PASSWORD
```

!!! warning
    Never commit `secrets.yaml` to a public repository.

## Next step

Continue with [Build & flash](build-and-flash.md).
