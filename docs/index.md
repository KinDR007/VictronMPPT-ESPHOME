---
hide:
  - navigation
  - toc
---

<div class="hero" markdown>

# VictronMPPT-ESPHOME

ESPHome component to monitor a Victron device _(MPPT, SmartShunt, BMV, Phoenix Inverter ... )_ via VE.Direct / UART TTL, and to change its settings over VE.Direct HEX-mode.

[Get started](wiring.md){ .md-button .md-button--primary }
[Examples](examples/index.md){ .md-button }
[GitHub](https://github.com/KinDR007/VictronMPPT-ESPHOME){ .md-button }

</div>

<div class="grid cards" markdown>

-   :material-connection:{ .lg .middle } **Wiring**

    ---

    Connect the VE.Direct port to an ESP32 or ESP8266, directly or galvanically isolated.

    [:octicons-arrow-right-24: Wiring](wiring.md)

-   :material-download:{ .lg .middle } **Installation**

    ---

    Add the external component to your ESPHome configuration.

    [:octicons-arrow-right-24: Installation](installation.md)

-   :material-chip:{ .lg .middle } **Build & flash**

    ---

    Compile the firmware and upload it over USB or OTA.

    [:octicons-arrow-right-24: Build & flash](build-and-flash.md)

-   :material-test-tube:{ .lg .middle } **Testing**

    ---

    Verify the data, debug the UART and emulate a device without hardware.

    [:octicons-arrow-right-24: Testing](testing.md)

-   :material-file-code:{ .lg .middle } **Examples**

    ---

    Ready-to-use configurations for MPPT, SmartShunt, Phoenix, Orion XS and more.

    [:octicons-arrow-right-24: Examples](examples/index.md)

-   :material-cog-transfer:{ .lg .middle } **HEX-mode (settings)**

    ---

    Read any register and change settings such as the charge current or the charger mode from Home Assistant.

    [:octicons-arrow-right-24: HEX-mode](hex-mode.md)

-   :material-format-list-bulleted:{ .lg .middle } **Entities**

    ---

    All 71 sensors, binary sensors and text sensors with their VE.Direct labels.

    [:octicons-arrow-right-24: Entities](entities.md)

</div>

## At a glance

| Feature | Details |
| --- | --- |
| **Interface** | VE.Direct (UART TTL, 19200 baud): Text-mode read-only, HEX-mode read and write |
| **Web interface** | Optional [page for the ESPHome web server](web-ui.md) with device picture, charts and settings, 8.4 kB, works offline |
| **Boards** | ESP32 recommended; ESP8266, BK72xx or RP2040 work as well, see [Requirements](installation.md#requirements) |
| **ESPHome** | 2024.6.0 or higher |
| **Devices** | All Victron devices providing a VE.Direct port, see [Supported devices](devices.md) |
| **Integration** | Home Assistant (native API) or MQTT |
| **License** | MIT |
