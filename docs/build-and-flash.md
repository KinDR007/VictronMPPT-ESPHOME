# Build & flash

ESPHome validates the configuration, compiles the firmware and uploads it in one step. Pick the way you run ESPHome.

## ESPHome command line

### 1. Install ESPHome

```bash
pip3 install esphome
```

### 2. Get an example configuration

```bash
# Clone this repository (it contains the example configurations)
git clone https://github.com/KinDR007/VictronMPPT-ESPHOME.git
cd VictronMPPT-ESPHOME
```

Create the [`secrets.yaml`](installation.md#secrets) next to the examples.

### 3. Validate, compile and upload

| Step | Command |
| --- | --- |
| Validate the configuration | `esphome config smartsolar-mppt-esp8266-example.yaml` |
| Compile only | `esphome compile smartsolar-mppt-esp8266-example.yaml` |
| Upload a compiled firmware | `esphome upload smartsolar-mppt-esp8266-example.yaml` |
| Show the logs | `esphome logs smartsolar-mppt-esp8266-example.yaml` |
| **All of the above** | `esphome run smartsolar-mppt-esp8266-example.yaml` |

The first upload has to be done over USB. ESPHome asks which port to use, or pass it explicitly:

```bash
esphome run smartsolar-mppt-esp8266-example.yaml --device /dev/ttyUSB0
```

Once the firmware is running and connected to Wi-Fi, later uploads are done over the air (OTA). Pass the IP address or host name as `--device` if mDNS is not available.

### Build against the local clone

The examples fetch the component from the `main` branch on GitHub. To build the components of your local clone instead (e.g. while developing), override the `external_components_source` substitution:

```bash
esphome -s external_components_source components run smartsolar-mppt-esp8266-example.yaml
```

The helper scripts in the repository do exactly that:

```bash
./test-esp8266.sh            # run smartsolar-mppt-esp8266-example.yaml
./test-esp8266.sh compile    # compile only
./test-esp32.sh              # run debug-esp32-example.yaml
```

## ESPHome Dashboard / Home Assistant add-on

1. Open the ESPHome Dashboard and create a new device (or edit an existing one).
2. Paste the [minimal configuration](installation.md#minimal-configuration) or one of the [examples](examples/index.md). Keep the `wifi`, `api` and `ota` sections the dashboard generated for your device.
3. Click **Install**. Use **Plug into this computer** or **Manual download** for the first upload, **Wirelessly** for all following ones.

!!! tip
    The dashboard keeps its own `secrets.yaml`. Add the keys referenced by your configuration there.

## Next step

Continue with [Testing](testing.md).
