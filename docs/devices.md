# Supported devices

All Victron devices providing a VE.Direct port are supported. The devices below have been tested.

<div class="grid cards" markdown>

-   :material-solar-panel:{ .lg .middle } **MPPT solar chargers**

    ---

    - SmartSolar MPPT 75/10 rev2 (0xA074)
    - SmartSolar MPPT 75/15
    - SmartSolar MPPT 100/15
    - SmartSolar MPPT 100/20
    - BlueSolar MPPT 100/30
    - SmartSolar MPPT 150/35
    - SmartSolar MPPT 150/45
    - SmartSolar MPPT 150/60
    - SmartSolar MPPT 150/70 rev3 (0xA06C)
    - SmartSolar MPPT VE.Can 150/100 rev2 (Using VE.Direct port)
    - SmartSolar MPPT 250/70

    [:octicons-arrow-right-24: Example](examples/smartsolar-mppt.md)

-   :material-battery-charging-medium:{ .lg .middle } **Battery monitors**

    ---

    - SmartShunt 500A/50mV
    - BMV-600
    - BMV-700
    - BMV-710
    - BMV-712 Smart (0xA381)

    [:octicons-arrow-right-24: Example](examples/smartshunt.md)

-   :material-sine-wave:{ .lg .middle } **Inverters**

    ---

    - Phoenix Inverter 12/500
    - Multi RS Solar 48V 6000VA 230V (0xA442)

    [:octicons-arrow-right-24: Phoenix example](examples/phoenix-inverter.md) ·
    [:octicons-arrow-right-24: Multi RS example](examples/multi-rs.md)

-   :material-power-plug-battery:{ .lg .middle } **AC chargers**

    ---

    - Blue Smart IP65 Charger 12|25
    - Blue Smart IP22 Charger 24|8 (0xA332)

    [:octicons-arrow-right-24: Example](examples/bluesmart-charger.md)

-   :material-swap-horizontal:{ .lg .middle } **DC-DC converters**

    ---

    - Orion XS 12|12

    [:octicons-arrow-right-24: Example](examples/orion-xs.md)

</div>

## HEX-mode

[HEX-mode](hex-mode.md) works with every device that answers VE.Direct HEX requests. Presets exist for these product families, see [HEX presets](hex-presets.md):

| Family | Devices | Presets from |
| --- | --- | --- |
| `mppt` | SmartSolar / BlueSolar MPPT | Victron BlueSolar HEX protocol document |
| `bmv` | BMV-70x, BMV-712, SmartShunt | Victron BMV-7xx HEX protocol document |
| `inverter` | Phoenix Inverter | Victron Phoenix Inverter HEX protocol document |
| `orion` | Orion XS | Victron Orion XS HEX protocol document |
| `charger` | Blue Smart IP22 / IP65 chargers | derived, not verified on a device |

Devices without a family (Multi RS, Phoenix Smart chargers) can use register entities with `register:` and `type:` from the Victron documents. HEX-mode has not been verified on the devices above yet; please report your results.

Your device works but is not listed? Open an [issue](https://github.com/KinDR007/VictronMPPT-ESPHOME/issues) or a pull request to add it.
