# Examples

Every example is a complete configuration from the repository root, validated and partly compiled by the CI on every change. Copy it, adjust the board, pins and `secrets.yaml`, and flash it.

For a new setup use an ESP32: the ESP8266 examples work, but leave little memory for HEX-mode or more devices, see [Requirements](../installation.md#requirements).

<div class="grid cards" markdown>

-   :material-solar-panel:{ .lg .middle } **Solar charger (MPPT)**

    ---

    SmartSolar and BlueSolar MPPT charge controllers.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](smartsolar-mppt.md)

-   :material-tune:{ .lg .middle } **Solar charger, advanced**

    ---

    An MPPT configuration with unit conversions, template sensors and diagnostics.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](smartsolar-mppt-advanced.md)

-   :material-cog-transfer:{ .lg .middle } **Solar charger, HEX-mode**

    ---

    Registers and settings over VE.Direct HEX-mode: charge current and voltages, charger mode, load output, equalisation.

    <small>ESP32, ESP8266</small>

    [:octicons-arrow-right-24: Open](smartsolar-mppt-hex.md)

-   :material-lan:{ .lg .middle } **Multiple devices**

    ---

    Two MPPT chargers on one ESP, each on its own UART bus.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](multiple-devices.md)

-   :material-battery-charging-medium:{ .lg .middle } **Battery monitor (SmartShunt / BMV)**

    ---

    SmartShunt and BMV battery monitors.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](smartshunt.md)

-   :material-cog-transfer:{ .lg .middle } **Battery monitor, HEX-mode**

    ---

    SmartShunt / BMV-712 settings: capacity, charged voltage, alarms, relay.

    <small>ESP32</small>

    [:octicons-arrow-right-24: Open](smartshunt-hex.md)

-   :material-sine-wave:{ .lg .middle } **Phoenix Inverter**

    ---

    Phoenix inverters with VE.Direct port.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](phoenix-inverter.md)

-   :material-cog-transfer:{ .lg .middle } **Phoenix Inverter, HEX-mode**

    ---

    Inverter mode, relay, low battery shutdown and saving the settings.

    <small>ESP32</small>

    [:octicons-arrow-right-24: Open](phoenix-inverter-hex.md)

-   :material-power-plug-battery:{ .lg .middle } **Phoenix Charger**

    ---

    Phoenix Smart chargers with up to three outputs.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](phoenix-charger.md)

-   :material-battery-charging:{ .lg .middle } **Blue Smart Charger**

    ---

    Blue Smart IP65 and IP22 chargers.

    <small>ESP32, ESP8266</small>

    [:octicons-arrow-right-24: Open](bluesmart-charger.md)

-   :material-cog-transfer:{ .lg .middle } **Blue Smart Charger, HEX-mode**

    ---

    Maximum charge current. Presets not verified on a device.

    <small>ESP32</small>

    [:octicons-arrow-right-24: Open](bluesmart-charger-hex.md)

-   :material-swap-horizontal:{ .lg .middle } **Orion XS DC-DC**

    ---

    Orion XS DC-DC charger.

    <small>ESP32, ESP8266</small>

    [:octicons-arrow-right-24: Open](orion-xs.md)

-   :material-cog-transfer:{ .lg .middle } **Orion XS DC-DC, HEX-mode**

    ---

    Charger mode, charger or power supply, charge current, engine detection.

    <small>ESP32</small>

    [:octicons-arrow-right-24: Open](orion-xs-hex.md)

-   :material-home-battery:{ .lg .middle } **Multi RS Solar**

    ---

    Multi RS Solar inverter/charger with integrated MPPT.

    <small>ESP8266</small>

    [:octicons-arrow-right-24: Open](multi-rs.md)

-   :material-bug:{ .lg .middle } **Debug**

    ---

    Logs the raw VE.Direct traffic. Use it when a device does not work out of the box.

    <small>ESP32, ESP8266</small>

    [:octicons-arrow-right-24: Open](debug.md)

</div>
