# Web interface

A web page for the ESPHome [web server](https://esphome.io/components/web_server/) made for Victron devices: a picture of the device, the main values with charts, the energy flow, the settings as switches, selects, numbers and buttons, and the log. It replaces only the page of the web server. The web server itself, its API and Home Assistant are unchanged.

![Web interface of an MPPT solar charger](assets/images/web-ui/mppt.png)

- **Light**: 8.4 kB (gzip) stored in the firmware, no fonts, no libraries.
- **Offline**: the page loads nothing from the internet. The default page of ESPHome loads its script and icons from the internet.
- **Charts** of the measured values, kept in the browser (the last 180 values, gone after a reload).
- **Works on phones**: the cards stack on narrow screens.

## Enable it

1. Download [`victron-ui.js`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/web/victron-ui.js) and [`victron-ui.css`](https://github.com/KinDR007/VictronMPPT-ESPHOME/blob/main/web/victron-ui.css) next to your configuration:

    ```bash
    curl -LO https://raw.githubusercontent.com/KinDR007/VictronMPPT-ESPHOME/main/web/victron-ui.js
    curl -LO https://raw.githubusercontent.com/KinDR007/VictronMPPT-ESPHOME/main/web/victron-ui.css
    ```

2. Add the web server with the two files and set the device family in `comment`:

    ```yaml
    esphome:
      name: victron-mppt
      comment: "victron:mppt"  # mppt, bmv, inverter, orion or charger

    web_server:
      port: 80
      version: 3
      js_url: ""  # do not load the default page from the internet
      js_include: victron-ui.js
      css_include: victron-ui.css
    ```

3. Flash the device and open `http://<device-ip>/`.

The ESP32 HEX-mode [examples](examples/index.md) of every family have the web interface enabled. `js_include` and `css_include` store the files in the firmware. Every option of the web server still works, e.g. `auth` for a password or `log: false` to hide the log.

??? note "Without downloading the files"

    The page can also load the files from the internet, like the default page of ESPHome. Nothing is stored in the firmware, but the page needs an internet connection:

    ```yaml
    web_server:
      port: 80
      version: 3
      js_url: https://cdn.jsdelivr.net/gh/KinDR007/VictronMPPT-ESPHOME@main/web/victron-ui.js
      css_url: https://cdn.jsdelivr.net/gh/KinDR007/VictronMPPT-ESPHOME@main/web/victron-ui.css
    ```

## Device families

The page is the same for every device, the family selects the picture, the main values and the energy flow. Set it with `comment: "victron:<family>"`. Without it the page guesses the family from the entity names.

The main values and the energy flow are found by the entity **name** (case does not matter), as in the [examples](examples/index.md). All other entities appear in the cards below: settings in **Settings**, entities with `entity_category: diagnostic` in **Diagnostics**, everything else in **Measurements**. A text sensor with "state" or "mode" in its name is shown as the state of the device.

### Solar charger (MPPT)

```yaml
esphome:
  comment: "victron:mppt"
```

Main values: `Panel power`, `Battery voltage`, `Battery current`, `Yield today`. Energy flow: `Panel power` and `Panel voltage` to `Battery voltage` and `Battery current`.

![Web interface of an MPPT solar charger](assets/images/web-ui/mppt.png)

### Battery monitor (SmartShunt / BMV)

```yaml
esphome:
  comment: "victron:bmv"
```

Main values: `State of charge` as a gauge, `Battery voltage`, `Battery current`, `Power`, `Time to go` (shown in hours and minutes).

![Web interface of a SmartShunt battery monitor](assets/images/web-ui/bmv.png)

### Phoenix Inverter

```yaml
esphome:
  comment: "victron:inverter"
```

Main values: `AC out apparent power`, `AC out voltage`, `AC out current`, `Battery voltage`. Energy flow: battery to the AC loads.

![Web interface of a Phoenix Inverter](assets/images/web-ui/inverter.png)

### Orion XS DC-DC charger

```yaml
esphome:
  comment: "victron:orion"
```

Main values: `Input power`, `Input voltage`, `Output voltage`, `Output current`. Energy flow: input to the battery.

![Web interface of an Orion XS DC-DC charger](assets/images/web-ui/orion.png)

### Blue Smart Charger

```yaml
esphome:
  comment: "victron:charger"
```

Main values: `Battery voltage`, `Battery current` and a sensor with "temperature" in its name. Energy flow: mains to the battery.

![Web interface of a Blue Smart Charger](assets/images/web-ui/charger.png)

### On a phone

![Web interface on a phone](assets/images/web-ui/mppt-mobile.png){ width="320" }

## Resources

Measured on an ESP32-S3 (ESP-IDF, ESPHome 2026.5) with an MPPT configuration in HEX-mode: 15 entities, web server, API and debug sensors. Each variant was flashed and started fresh, then measured 30 s without and 60 s with the page open in a browser.

| | Default page, from the internet | Default page, stored (`local: true`) | **This page** |
| --- | --- | --- | --- |
| Firmware size | 799,539 B | 877,187 B (+77.6 kB) | **808,275 B (+8.7 kB)** |
| Static RAM | 48,244 B | 48,244 B | 48,252 B |
| Lowest free heap while the page loads | −2.3 kB | −7.2 kB | −5.7 kB |
| Sent by the ESP to load the page | 0.5 kB | 78 kB | 9.4 kB |
| Needs an internet connection | yes (script, icons) | yes (icons) | **no** |
| Loop time, average / maximum | 24 / 58 ms | 26 / 57 ms | 23 / 59 ms |

The C++ part of the web server is the same in all three variants. The page adds 8.7 kB of flash; RAM is used only while the ESP sends the files. The effect on the CPU is not measurable: the loop time stays within its normal spread. With the default page from the internet the ESP sends almost nothing, but the browser needs internet access to show the page at all.

The page was not measured on an ESP8266; it works the same way there. See [Requirements](installation.md#requirements) for the memory of the ESP8266.

## Development

`web/preview/mock_server.py` emulates the web server of a device with changing values, so the page can be changed and checked without hardware:

```bash
python3 web/preview/mock_server.py mppt --port 8080   # mppt, bmv, inverter, orion, charger
```

Open `http://localhost:8080/`; changes to `web/victron-ui.js` and `web/victron-ui.css` show after a reload. `--url` serves the page as `js_url` / `css_url` load it. The page talks to the web server through its event stream (`/events`) and its REST API (`POST /<domain>/<name>/<action>`), see the [web server API](https://esphome.io/web-api/).
