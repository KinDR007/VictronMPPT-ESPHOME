<div align="center">

# VictronMPPT-ESPHOME

ESPHome component to monitor a Victron device _(MPPT, SmartShunt, BMV, Phoenix Inverter ... )_ via ve.direct / UART TTL

[![CI](https://github.com/KinDR007/VictronMPPT-ESPHOME/actions/workflows/ci.yaml/badge.svg)](https://github.com/KinDR007/VictronMPPT-ESPHOME/actions/workflows/ci.yaml)
[![License: MIT](https://img.shields.io/github/license/KinDR007/VictronMPPT-ESPHOME)](LICENSE)
[![ESPHome](https://img.shields.io/badge/ESPHome-2024.6.0%2B-000000?logo=esphome)](https://github.com/esphome/esphome/releases)
![Platforms](https://img.shields.io/badge/platform-ESP32%20%7C%20ESP8266%20%7C%20BK72xx%20%7C%20RP2040-blue)

[Supported devices](#supported-devices) •
[Requirements](#requirements) •
[Schematics](#schematics) •
[Installation](#installation) •
[Entities](#entities) •
[Debugging](#debugging)

</div>

---

## Supported devices

All Victron devices providing a ve.direct port.

### Tested devices

<details>
<summary><b>MPPT solar chargers</b> (11)</summary>

- Victron SmartSolar MPPT 75/10 rev2 (0xA074)
- Victron SmartSolar MPPT 75/15
- Victron SmartSolar MPPT 100/15
- Victron SmartSolar MPPT 100/20
- Victron BlueSolar MPPT 100/30
- Victron SmartSolar MPPT 150/35
- Victron SmartSolar MPPT 150/45
- Victron SmartSolar MPPT 150/60
- Victron SmartSolar MPPT 150/70 rev3 (0xA06C)
- Victron SmartSolar MPPT VE.Can 150/100 rev2 (Using VE.Direct port)
- Victron SmartSolar MPPT 250/70

</details>

<details>
<summary><b>Inverters</b> (2)</summary>

- Victron Phoenix Inverter 12/500
- Victron Multi RS Solar 48V 6000VA 230V (0xA442)

</details>

<details>
<summary><b>AC chargers</b> (2)</summary>

- Victron Blue Smart IP65 Charger 12|25
- Victron Blue Smart IP22 Charger 24|8 (0xA332)

</details>

<details>
<summary><b>DC-DC converters</b> (1)</summary>

- Victron Orion XS 12|12

</details>

<details>
<summary><b>Battery monitors</b> (5)</summary>

- Victron SmartShunt 500A/50mV
- Victron BMV-600
- Victron BMV-700
- Victron BMV-710
- Victron BMV-712 Smart (0xA381)

</details>

## Requirements

- [ESPHome 2024.6.0 or higher](https://github.com/esphome/esphome/releases).
- An ESP32 board (recommended, required for HEX-mode with several entities or devices). ESP8266, BK72xx and RP2040 work as well, an ESP8266 is fine for Text-mode with one device. See [Requirements](docs/installation.md#requirements).

## Schematics

> [!WARNING]
> [The TX voltage of the VE.Direct interface depends on the product: Some are 5V, others 3.3V!](https://www.victronenergy.com/live/vedirect_protocol:faq#q4is_the_vedirect_interface_33_or_5v)
>
> Please measure the voltage between TX and GND. In case of a logic level of 5V you should add a voltage divider or logic level converter between the ESP and the Victron device.
>
> [HEX-mode](docs/hex-mode.md) (`protocol: hex`) talks in both directions: also connect the ESP TX to the device RX. For a 5V device use a bidirectional logic level converter.

<p align="center">
  <img src="images/vedirect-wiring.svg" alt="UART-TTL wiring between the Victron VE.Direct port and the ESP32/ESP8266 (device TX to ESP RX; ESP TX to device RX for HEX-mode only), and the pinout of the JST-PH 2.0mm jack: GND, RX, TX, VCC" width="100%">
</p>

<details>
<summary>ASCII version</summary>

```text
                UART-TTL
┌────────────────┐                ┌──────────────────┐
│           GND o│<-------------->│o GND             │
│ Victron    TX o│--------------->│o D7 (RX)  ESP32/ │
│ Charger    RX o│<- - - - - - - -│o D8 (TX) ESP8266 │<-- GND
│            5V o│                │                  │<-- 3.3V
└────────────────┘                └──────────────────┘

# - - - : HEX-mode only (protocol: hex)

# UART-TTL jack (JST-PH 2.0mm pinch)
┌─── ─────── ────┐
│                │
│ O   O   O   O  │
│GND  RX  TX VCC │
└────────────────┘
```

</details>

> [!TIP]
> If you are unsure about to pin order please measure the voltage between GND and VCC (5V). If you measure a positive voltage you know the position of VCC and GND!

### JST-PH jack (direct connection noninsulated)

| Pin | Purpose | ESP8266 pin | ESP32 pin |
| :-: | :------ | :---------- | :-------- |
| **1** | **GND** | **GND** | **GND** |
| 2 | RX | D8 (**TX**), HEX-mode only | GPIO17 (**TX**), HEX-mode only |
| **3** | **TX** | D7 (**RX**) | GPIO16 (**RX**) |
| 4 | 5V | | |

<table>
  <tr>
    <td width="50%">
      <a href="images/circuit.jpg" target="_blank"><img src="images/circuit_thumbnail.jpg" alt="Wiring of the ESP to the VE.Direct port"></a>
    </td>
    <td>
      <img width="70" alt="JST-PH connector, lock downwards" src="https://github.com/KinDR007/VictronMPPT-ESPHOME/assets/61905170/184607a8-4a18-437d-a859-d32b5c329a0b"><br>
      <sub>note: <em>JST-PH connector on this image has lock downwards</em></sub>
    </td>
  </tr>
</table>

> [!CAUTION]
> According to the [VE.direct FAQ](https://www.victronenergy.com/live/vedirect_protocol:faq), the 5V/3.3 pin has a strict current limitation, allowing only 10mA on average with occasional 20mA bursts lasting up to 5 milliseconds. ESP devices like the ESP8266 and ESP32 draw significantly more current than this limit, typically several hundred milliamperes during startup and an additional 100-150mA when transmitting, which would immediately overload and permanently damage the Victron device's power circuit. Therefore, powering an ESP directly from these pins is not possible.

> [!NOTE]
> ~~_Level shifter (5V<->3.3V)between esp32 and mppt is not necessary_ (tested on esp32 nodemcu v1 and MPPT 75/115 , MPPT 150/35 and smartshunt 500A)~~

### Safe connection (insulated)

Use `ADUM 1201` for galvanic isolation between ESP and Victron Devices (or make an insulated cable for Ve.direct)

| Ve.Direct <img width="70" alt="JST-PH lock downwards" src="https://github.com/KinDR007/VictronMPPT-ESPHOME/assets/61905170/184607a8-4a18-437d-a859-d32b5c329a0b"> _downwards_ | Ve.Direct <img width="70" alt="JST-PH lock upward" src="https://github.com/KinDR007/VictronMPPT-ESPHOME/assets/61905170/c1e2f7c5-c9c1-4b34-9c8e-fb6dc1e144dd"> **upward** | Purpose (wire color) | connect | ADUM1201 #2 | ADUM1201 #1 | connect | ESP8266 pin | ESP32 pin | USB TTL cable |
| :-: | :-: | :--- | :-: | :-: | :-: | :-: | :--- | :--- | :--- |
| _1_ | **1** | **GND** (black) | ↔ | **GND2** | **GND1** | ↔ | **GND** | **GND** | **GND** |
| _2_ | **2** | **RX** (red) | ↔ | **VOB** | **VIB** | ↔ | D8 (**TX**) | GPIO17 (**TX**) | **TX** |
| _3_ | **3** | **TX** (white) | ↔ | **VIA** | **VOA** | ↔ | D7 (**RX**) | GPIO16 (**RX**) | **RX** |
| _4_ | **4** | **5V** or **3V3** (yellow) | ↔ | **VDD2** | **VDD1** | ↔ | **3V3 or 5V** | **3V3 or 5V** | **3V3 or 5V** |

> [!IMPORTANT]
> Note that if the VE.direct RX line is connected to VOB on the ADUM1201, the corresponding VIB needs to be connected to a valid signal, i.e. VDD1 or GND1. Depending on the RX pin configuration of the device, this might enable/disable the device. Check the device documentation for details. If unsure and you use Text-mode only, best leave the RX line unconnected (HEX-mode needs it), in which case the VIB pin of the ADUM still should be tied to VDD1 or GND1 to not have it floating.

<p align="center">
  <img src="https://github.com/KinDR007/VictronMPPT-ESPHOME/assets/61905170/9c7cf60c-fb19-404a-9c6e-7a17bc463ead" alt="adum1201_">
</p>

<p align="center">
  <a href="https://www.ebay.com/itm/176094311751?var=475546476315&norover=1&mkevt=1&mkrid=711-168613-066356-2&mkcid=2&itemid=475546476315_176094311751&targetid=295222477609&device=c&mktype=pla&googleloc=1003785&poi=&campaignid=20797276730&mkgroupid=155163397599&rlsatarget=pla-295222477609&abcId=&merchantid=119648210&gad_source=1&gbraid=0AAAAAD_QDh8nutO0oonh8hgwFzBcKUcJc&gclid=Cj0KCQjw-ai0BhDPARIsAB6hmP6RN5aHtdBKIpl4EERR_dzQcCZcNqUsNd9KJGAJuTSsmuLnHL7lLs4aAnRtEALw_wcB"><img src="https://img.shields.io/badge/Buy_on-Ebay-e53238?style=for-the-badge&logo=ebay&logoColor=white" alt="Buy on Ebay"></a>
  <a href="https://www.aliexpress.com/item/1005005362881990.html?spm=a2g0o.productlist.main.55.22b97SeK7SeKfK&algo_pvid=8aa6f818-a16f-465d-a50d-d974fbbda803&algo_exp_id=8aa6f818-a16f-465d-a50d-d974fbbda803-27&pdp_npi=4%40dis%21CZK%2153.02%2129.24%21%21%212.23%211.23%21%40210387a117203472445525945efb01%2112000032744813603%21sea%21CZ%210%21AB&curPageLogUid=lG8tIpV8MVs7&utparam-url=scene%3Asearch%7Cquery_from%3A"><img src="https://img.shields.io/badge/Buy_on-Aliexpress-ff4747?style=for-the-badge&logo=aliexpress&logoColor=white" alt="Buy on Aliexpress"></a>
</p>

---

## Installation

You can install this component with [ESPHome external components feature](https://esphome.io/components/external_components.html) like this:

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

or just use the `smartsolar-mppt-esp8266-example.yaml` as proof of concept:

```bash
# Install esphome
pip3 install esphome

# Clone this repository (it contains the example configurations)
git clone https://github.com/KinDR007/VictronMPPT-ESPHOME.git
cd VictronMPPT-ESPHOME

# Create a secrets.yaml containing some setup specific secrets
cat > secrets.yaml <<EOF
mqtt_host: MY_MQTT_HOST
mqtt_username: MY_MQTT_USERNAME
mqtt_password: MY_MQTT_PASSWORD

wifi_ssid: MY_WIFI_SSID
wifi_password: MY_WIFI_PASSWORD
EOF

# Validate the configuration, create a binary, upload it, and start logs
# (the example fetches the component from the main branch on GitHub)
esphome run smartsolar-mppt-esp8266-example.yaml

# Optional: build against the components of the local clone instead
esphome -s external_components_source components run smartsolar-mppt-esp8266-example.yaml
```

> [!NOTE]
> The `uart_id` and `victron_id` is optional if you use a single UART / victron device. All sensors are optional.

### Throttle

The victron device sends its data once per second. Devices with many fields (e.g. BMV-70x/712, SmartShunt) split it into several blocks, each with its own checksum. To reduce the update interval of the ESPHome entities please use the `throttle` parameter to discard whole blocks:

- Each block type (identified by its first field) is published at most once per interval, so all values of the device are updated once per interval.
- The first block of each type after boot is published immediately.
- The interval is rounded to the nearest second (halves are rounded up). `throttle: 2s` and `throttle: 1500ms` publish every second block of a type, `throttle: 1s` (default) every block.
- Blocks dropped because of a checksum error do not count, the next valid block of that type is published.

> [!TIP]
> To throttle single entities, use the [sensor filters](https://esphome.io/components/sensor/#sensor-filters) of ESPHome instead (e.g. `throttle` or `throttle_average`).

### Checksum validation

Every block sent by the victron device ends with a checksum. By default (`validate_checksum: true`) a block with a checksum mismatch is dropped and none of its values are published. Set `validate_checksum: false` to publish the values as they arrive, even from a corrupted block; a warning is logged for every block with a checksum error.

```yaml
victron:
  id: victron0
  uart_id: uart_0
  validate_checksum: true
```

### HEX-mode (settings)

With `protocol: hex` the component also reads single registers and changes device settings (e.g. maximum charge current, charger mode) through the VE.Direct HEX protocol. It needs the TX line connected and adds the `number`, `select`, `switch` and `button` platforms. See [HEX-mode](docs/hex-mode.md), the [controls of each device family](docs/hex-presets.md) and the ESP32 examples [MPPT](smartsolar-mppt-esp32-example-hex.yaml), [SmartShunt / BMV](smartshunt-esp32-example-hex.yaml), [Phoenix Inverter](phoenix-inverter-esp32-example-hex.yaml), [Orion XS](orion-xs-esp32-example-hex.yaml) and [Blue Smart Charger](bluesmart-charger-esp32-example-hex.yaml).

```yaml
victron:
  id: victron0
  uart_id: uart_0
  protocol: hex
  hex:
    device_family: mppt  # mppt, bmv, inverter, orion or charger

number:
  - platform: victron
    preset: battery_maximum_current
    name: "Max charge current"
    max_value: 15
```

> [!WARNING]
> Many settings are stored in the device flash. The component writes only on a change, skips unchanged values and writes each flash setting at most once per `min_write_interval` (default 60 s). Do not drive settings from fast changing values.

- [HEX-mode](docs/hex-mode.md): quick start, how it works, register entities, actions, lambdas, device notes
- [HEX presets](docs/hex-presets.md): all register presets per product family
- Documentation site: [kindr007.github.io/VictronMPPT-ESPHOME](https://kindr007.github.io/VictronMPPT-ESPHOME/)
- Documentation of the `dev` branch: [kindr007.github.io/VictronMPPT-ESPHOME/dev](https://kindr007.github.io/VictronMPPT-ESPHOME/dev/)
- [Wiki](https://github.com/KinDR007/VictronMPPT-ESPHOME/wiki): the same documentation of `main` and `dev`, generated from `docs/`

### Web interface

An optional page for the ESPHome web server with a picture of the device, the main values with charts, the energy flow and the settings. It adds 8.4 kB to the firmware and works without internet. See [Web interface](docs/web-ui.md).

<img src="docs/assets/images/web-ui/mppt.png" alt="Web interface of an MPPT solar charger" width="100%">

## Entities

### Binary sensors

| Label | Sensor name |
| :---- | :---------- |
| LOAD | `load_state` |
| Relay | `relay_state` |

### Sensors

<details>
<summary><b>Show all 54 sensors</b></summary>

| Label | Sensor name |
| :---- | :---------- |
| AC_OUT_V | `ac_out_voltage` |
| AC_OUT_I | `ac_out_current` |
| AC_OUT_S | `ac_out_apparent_power` |
| CE | `consumed_amp_hours` |
| CS | `charging_mode_id` |
| DM | `midpoint_deviation_of_the_battery_bank` |
| ERR | `error_code` |
| HSDS | `day_number` |
| MPPT | `tracking_mode_id` |
| I | `battery_current` |
| I2 | `battery_current_2` |
| I3 | `battery_current_3` |
| IL | `load_current` |
| MODE | `device_mode_id` |
| MON | `dc_monitor_mode_id` |
| OR | `off_reason_bitmask` |
| P | `instantaneous_power` |
| PPV | `panel_power` |
| SOC | `state_of_charge` |
| T | `battery_temperature` |
| TTG | `time_to_go` |
| VPV | `panel_voltage` |
| V | `battery_voltage` |
| V2 | `battery_voltage_2` |
| V3 | `battery_voltage_3` |
| VM | `midpoint_voltage_of_the_battery_bank` |
| VS | `auxiliary_battery_voltage` |
| WARN | `warning_code` |
| H1 | `depth_of_the_deepest_discharge` |
| H2 | `depth_of_the_last_discharge` |
| H3 | `depth_of_the_average_discharge` |
| H4 | `number_of_charge_cycles` |
| H5 | `number_of_full_discharges` |
| H6 | `cumulative_amp_hours_drawn` |
| H7 | `min_battery_voltage` |
| H8 | `max_battery_voltage` |
| H9 | `last_full_charge` |
| H10 | `number_of_automatic_synchronizations` |
| H11 | `number_of_low_main_voltage_alarms` |
| H12 | `number_of_high_main_voltage_alarms` |
| H13 | `number_of_low_auxiliary_voltage_alarms` |
| H14 | `number_of_high_auxiliary_voltage_alarms` |
| H15 | `min_auxiliary_battery_voltage` |
| H16 | `max_auxiliary_battery_voltage` |
| H17 | `amount_of_discharged_energy` |
| H18 | `amount_of_charged_energy` |
| H19 | `yield_total` |
| H20 | `yield_today` |
| H21 | `max_power_today` |
| H22 | `yield_yesterday` |
| H23 | `max_power_yesterday` |
| DC_IN_V | `dc_input_voltage` |
| DC_IN_I | `dc_input_current` |
| DC_IN_P | `dc_input_power` |

</details>

### Text sensors

<details>
<summary><b>Show all 15 text sensors</b></summary>

| Label | Sensor name |
| :---- | :---------- |
| Alarm | `alarm_condition_active` |
| AR | `alarm_reason` |
| BMV | `model_description` |
| CS | `charging_mode` |
| ERR | `error` |
| FW | `firmware_version` |
| FWE | `firmware_version_24bit` |
| HC# | `hardware_revision` |
| MODE | `device_mode` |
| MON | `dc_monitor_mode` |
| MPPT | `tracking_mode` |
| OR | `off_reason` |
| PID | `device_type` |
| WARN | `warning` |
| SER# | `serial_number` |

</details>

## Debugging

If this component doesn't work out of the box for your device please flash the `debug-esp8266-example.yaml` and create an issue providing the full ESPHome log.

```bash
esphome run debug-esp8266-example.yaml
```

## Thanks

Big thanks for help to [@ssieb](https://github.com/ssieb) for the support!

Thanks to everyone who contributed to this project:

<a href="https://github.com/KinDR007/VictronMPPT-ESPHOME/graphs/contributors">
  <img src="https://contrib.rocks/image?repo=KinDR007/VictronMPPT-ESPHOME" alt="Contributors">
</a>
