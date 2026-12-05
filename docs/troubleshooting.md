# Troubleshooting

??? question "No values are published"
    - Check that **GND** and the device's **TX** are connected, and that TX goes to the ESP's `rx_pin`.
    - Check `baud_rate: 19200`.
    - Flash the [debug configuration](examples/debug.md). If no lines are logged, the problem is the wiring or the pin; if lines are logged, check the entity keys in your configuration.

??? question "`Dropping block due to checksum mismatch` in the log"
    The received block was corrupted and has been discarded. Typical causes are a 5 V signal on a 3.3 V input, noise on a long or unshielded cable or a missing GND. Use a level shifter or an [isolated connection](wiring.md#isolated-connection-recommended). As a last resort set [`validate_checksum: false`](configuration.md#checksum-validation).

??? question "Some entities stay `unknown`"
    Every device type sends only a subset of the fields. Flash the [debug configuration](examples/debug.md) to see which fields your device sends, and compare them with the VE.Direct labels on the [Entities](entities.md) page.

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

??? question "HEX-mode: Text-mode values become irregular"
    Some older devices pause Text-mode while they receive requests. Increase `hex.update_interval`, set `hex.keepalive: 0s` or read the values through register entities, see [HEX-mode](hex-mode.md#hub).

## Reporting an issue

If this component doesn't work out of the box for your device please flash the `debug-esp8266-example.yaml` and create an [issue](https://github.com/KinDR007/VictronMPPT-ESPHOME/issues) providing the full ESPHome log.

```bash
esphome run debug-esp8266-example.yaml
```
