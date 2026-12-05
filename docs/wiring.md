# Wiring

The VE.Direct port is a 4-pin JST-PH 2.0 mm jack carrying a TTL-level UART. In Text-mode (default) the component only reads data, so only **GND** and the device's **TX** line have to be connected. [HEX-mode](hex-mode.md) also needs the ESP TX connected to the device **RX** (pin 2).

![UART-TTL wiring between the Victron VE.Direct port and the ESP32/ESP8266, and the pinout of the JST-PH 2.0mm jack](assets/images/vedirect-wiring.svg){ .wiring-diagram }

!!! warning "Check the TX voltage first"
    [The TX voltage of the VE.Direct interface depends on the product: Some are 5V, others 3.3V!](https://www.victronenergy.com/live/vedirect_protocol:faq#q4is_the_vedirect_interface_33_or_5v)

    Please measure the voltage between TX and GND. In case of a logic level of 5V you should add a voltage divider or logic level converter between the ESP and the Victron device.

    HEX-mode talks in both directions: for a 5V device use a bidirectional logic level converter.

!!! danger "Do not power the ESP from the VE.Direct port"
    According to the [VE.direct FAQ](https://www.victronenergy.com/live/vedirect_protocol:faq), the 5V/3.3 pin has a strict current limitation, allowing only 10mA on average with occasional 20mA bursts lasting up to 5 milliseconds. ESP devices draw several hundred milliamperes during startup and an additional 100-150mA when transmitting, which would overload and permanently damage the Victron device's power circuit. Power the ESP from its own supply.

!!! tip "Finding the pin order"
    If you are unsure about the pin order please measure the voltage between GND and VCC (5V). If you measure a positive voltage you know the position of VCC and GND.

## Direct connection (non-isolated)

=== "ESP8266"

    | VE.Direct pin | Purpose | ESP8266 pin |
    | :-: | :-- | :-- |
    | **1** | **GND** | **GND** |
    | 2 | RX | Text-mode: not connected. HEX-mode: **D8** (TX) |
    | **3** | **TX** | **D7** (RX) |
    | 4 | 5V | not connected |

    ```yaml
    uart:
      id: uart_0
      tx_pin: D8  # Text-mode: not connected. HEX-mode: to VE.Direct RX
      rx_pin: D7
      baud_rate: 19200
      rx_buffer_size: 256
    ```

=== "ESP32"

    | VE.Direct pin | Purpose | ESP32 pin |
    | :-: | :-- | :-- |
    | **1** | **GND** | **GND** |
    | 2 | RX | Text-mode: not connected. HEX-mode: **GPIO17** (TX) |
    | **3** | **TX** | **GPIO16** (RX) |
    | 4 | 5V | not connected |

    ```yaml
    uart:
      id: uart_0
      tx_pin: GPIO17  # Text-mode: not connected. HEX-mode: to VE.Direct RX
      rx_pin: GPIO16
      baud_rate: 19200
      rx_buffer_size: 256
    ```

<figure markdown>
  [![Wiring of the ESP to the VE.Direct port](https://raw.githubusercontent.com/KinDR007/VictronMPPT-ESPHOME/main/images/circuit_thumbnail.jpg){ width="480" }](https://raw.githubusercontent.com/KinDR007/VictronMPPT-ESPHOME/main/images/circuit.jpg)
  <figcaption>The JST-PH connector on this image has its lock facing downwards.</figcaption>
</figure>

## Isolated connection (recommended)

Use an `ADUM1201` for galvanic isolation between the ESP and the Victron device, or make an insulated VE.Direct cable.

With several Victron devices on one ESP, isolate every VE.Direct port with its own ADUM1201. Their GND lines are often on different potentials (e.g. a battery monitor on the battery side of its shunt, a charger on the system side); joined through the ESP they bypass the shunt.

| VE.Direct pin | Purpose (wire color) | ADUM1201 side 2 | ADUM1201 side 1 | ESP8266 pin | ESP32 pin | USB TTL cable |
| :-: | :-- | :-: | :-: | :-- | :-- | :-- |
| **1** | **GND** (black) | GND2 | GND1 | GND | GND | GND |
| **2** | **RX** (red) | VOB | VIB | D8 (TX) | GPIO17 (TX) | TX |
| **3** | **TX** (white) | VIA | VOA | D7 (RX) | GPIO16 (RX) | RX |
| **4** | **5V** or **3V3** (yellow) | VDD2 | VDD1 | 3V3 or 5V | 3V3 or 5V | 3V3 or 5V |

!!! important "Do not leave VIB floating"
    If the VE.Direct RX line is connected to VOB on the ADUM1201, the corresponding VIB needs to be connected to a valid signal, i.e. VDD1 or GND1. Depending on the RX pin configuration of the device, this might enable/disable the device. Check the device documentation for details. If unsure and you use Text-mode only, leave the RX line unconnected (HEX-mode needs it), but still tie the VIB pin of the ADUM to VDD1 or GND1.

## Next step

Continue with the [Installation](installation.md).
