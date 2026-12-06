# Troubleshooting

??? question "No values are published"
    - Check that **GND** and the device's **TX** are connected, and that TX goes to the ESP's `rx_pin`.
    - Check `baud_rate: 19200`.
    - Flash the [debug configuration](examples/debug.md). If no lines are logged, the problem is the wiring or the pin; if lines are logged, check the entity keys in your configuration.

??? question "`Dropping block due to checksum mismatch` in the log"
    The received block was corrupted and has been discarded. Typical causes are a 5 V signal on a 3.3 V input, noise on a long or unshielded cable or a missing GND. Use a level shifter or an [isolated connection](wiring.md#isolated-connection-recommended). As a last resort set [`validate_checksum: false`](configuration.md#checksum-validation).

??? question "Some entities stay `unknown`"
    Every device type sends only a subset of the fields. Flash the [debug configuration](examples/debug.md) to see which fields your device sends, and compare them with the VE.Direct labels on the [Entities](entities.md) page.

    A field sent as `---` is unknown as well: a BMV that is not synchronised sends it for the state of charge, consumed Ah, time-to-go and history values, a SmartShunt configured as DC monitor for the battery values, and a device without temperature sensor for `T`. Time-to-go `-1` (the battery is not discharging) is unknown too.

??? question "`No valid block for 120 s, sensors set to unknown`"
    The device sent no valid block for the [`timeout`](configuration.md#timeout). This is expected when the device is switched off. Otherwise check the wiring and look for `Dropping block due to checksum mismatch` warnings. Set `timeout: 0s` to keep the last values instead. Binary sensors become unknown only with ESPHome 2025.7.0 or newer, text sensors keep their last state.

??? question "Values update too often"
    Use the hub option [`throttle`](configuration.md#throttle) to publish whole blocks less often, or the ESPHome [sensor filters](https://esphome.io/components/sensor/#sensor-filters) for single entities.

??? question "Can I power the ESP from the VE.Direct port?"
    No. The power pin of the VE.Direct port is limited to 10 mA on average, see the [wiring page](wiring.md).

??? question "`undefined reference to esphome::victron::...` after updating the component"
    The update added new source files, and an existing ESP32 build with the ESP-IDF framework did not pick them up. Clean the build once and compile again:

    ```bash
    esphome clean my-victron.yaml
    esphome run my-victron.yaml
    ```

??? question "HEX-mode: `No answer to HEX ping` in the log"
    The device does not answer requests. Check that the ESP TX is connected to the device RX (pin 2) and `tx_pin` is set, see [HEX-mode](hex-mode.md#wiring). Text-mode values still work without TX.

??? question "HEX-mode: `Device does not answer HEX requests`"
    The device answered at startup but then 3 requests in a row stayed without answer, e.g. after a restart of the device or a loose TX wire. The component retries the startup every 10 s and rejects writes meanwhile. Phoenix Inverters stop answering after 24 s without traffic: keep `hex.keepalive` at `20s` or less.

??? question "HEX-mode: a register entity stays `unknown`"
    - `Register 0x.... is not supported by the device, polling stopped`: the register does not exist on this product or firmware. Check the product family of the preset.
    - `Register 0x....: N bytes do not match the configured type`: the `type` does not fit the register, check the Victron document.
    - A value the device reports as "not available" (e.g. `0xFFFF` for a temperature without sensor) is published as unknown.
    - With `update_interval: never` the entity is updated only by asynchronous messages and writes.

??? question "HEX-mode: a setting jumps back after I change it"
    The write was rejected; the log tells why:

    - `Write to NVM register 0x.... rejected: last write N s ago, min_write_interval M s`: the same setting was changed again too soon. Wait or lower `hex.min_write_interval` (keep it in minutes, not seconds).
    - `Set of register 0x.... failed: flags 0x04 parameter error`: the device rejected the value, e.g. outside its range. Narrow `min_value` / `max_value` of the number.
    - `Write to register 0x.... rejected: device offline`: the device does not answer, see above.
    - `Register 0x.... not read yet, bits cannot be changed`: a `switch` with `bitmask` needs one successful read first.

??? question "HEX-mode: Phoenix Inverter forgets settings after a restart"
    The Phoenix Inverter keeps changed settings only after an explicit save. Add a `button` with `preset: inverter/nvm_command` and `value: 1` and press it after changing settings, see [Device notes](hex-mode.md#device-notes).

??? question "HEX-mode: `Register preset '...' differs between product families`"
    The preset name exists in several families with different registers. Set `hex.device_family` on the hub or write the family in front of the name, e.g. `preset: bmv/tail_current`. See [HEX presets](hex-presets.md).

??? question "HEX-mode: `Register 0x.... needs 'protocol: hex'`"
    Register entities need `protocol: hex` on the hub they reference with `victron_id`.

??? question "HEX-mode: Text-mode values become irregular"
    Some older devices pause Text-mode while they receive requests. Increase `hex.update_interval`, set `hex.keepalive: 0s` or read the values through register entities, see [HEX-mode](hex-mode.md#hub).

## Reporting an issue

If this component doesn't work out of the box for your device please flash the `debug-esp8266-example.yaml` and create an [issue](https://github.com/KinDR007/VictronMPPT-ESPHOME/issues) providing the full ESPHome log.

```bash
esphome run debug-esp8266-example.yaml
```
