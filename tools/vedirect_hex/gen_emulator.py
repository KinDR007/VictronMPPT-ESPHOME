"""Generates the ESPHome HEX emulators from the YAML profiles:

- tests/hex/emulator/profiles/<device>.h: C++ tables, one ProfileDef named
  PROFILE_<DEVICE> each, plus all.h including every profile,
- tests/hex/fake-hex-<device>.yaml: ESPHome configuration of the emulator."""

from __future__ import annotations

from pathlib import Path

from .registers import Profile, list_profiles, load_profile

TYPE_NAMES = {
    "un8": "UN8",
    "sn8": "SN8",
    "un16": "UN16",
    "sn16": "SN16",
    "un24": "UN24",
    "un32": "UN32",
    "sn32": "SN32",
    "string": "STRING",
    "bytes": "BYTES",
}
ACCESS_NAMES = {"r": "ACCESS_R", "w": "ACCESS_W", "rw": "ACCESS_RW"}


def identifier(device: str) -> str:
    return device.upper().replace("-", "_")


def _c_string(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def render(profile: Profile) -> str:
    ident = identifier(profile.device)
    lines = [
        "#pragma once",
        f"// Generated from tools/vedirect_hex/profiles/{profile.device}.yaml",
        "// by `python -m tools.vedirect_hex gen-emulator`. Do not edit.",
        # ESPHome `includes` copies every file flat into src/, the host build uses -I
        '#include "hex_emulator.h"',
        "",
        f"namespace vedirect_emu::profile_{ident.lower()} {{",
        "",
    ]
    for reg in profile.registers:
        data = reg.encode()
        body = ", ".join(f"0x{b:02X}" for b in data) if data else ""
        # Zero-length arrays are not standard C++: pad, the length field rules
        lines.append(
            f"static const uint8_t INIT_{reg.id:04X}[] = {{{body or '0x00'}}};"
        )
    lines += ["", "static const RegDef REGS[] = {"]
    for reg in profile.registers:
        size = len(reg.encode())
        lines.append(
            f"    {{0x{reg.id:04X}, Type::{TYPE_NAMES[reg.type]}, {ACCESS_NAMES[reg.access]}, "
            f"{str(reg.nvm).lower()}, {str(reg.async_).lower()}, "
            f"{str(reg.min is not None).lower()}, {str(reg.max is not None).lower()}, "
            f"{reg.min or 0}, {reg.max or 0}, {str(reg.also is not None).lower()}, {reg.also or 0}, INIT_{reg.id:04X}, {size}}},  // {reg.name}"
        )
    lines.append("};")
    lines.append("")
    for i, block in enumerate(profile.text_blocks):
        fields = ", ".join(
            f"{{{_c_string(label)}, {_c_string(value)}}}" for label, value in block
        )
        lines.append(f"static const TextField BLOCK_{i}[] = {{{fields}}};")
    blocks = ", ".join(
        f"{{BLOCK_{i}, {len(b)}}}" for i, b in enumerate(profile.text_blocks)
    )
    lines.append(f"static const TextBlock BLOCKS[] = {{{blocks}}};")
    lines += [
        "",
        "}  // namespace vedirect_emu::profile_" + ident.lower(),
        "",
        "namespace vedirect_emu {",
        "",
        f"static const ProfileDef PROFILE_{ident} = {{",
        f"    {_c_string(profile.name)},",
        f"    0x{profile.product_id:04X},",
        f"    0x{profile.firmware:X},",
        f"    {str(profile.text_mode == 'always').lower()},",
        f"    {profile.text_suspend_ms},",
        f"    {profile.text_period_ms},",
        f"    {profile.async_ms},",
        f"    {profile.async_window_ms},",
        f"    profile_{ident.lower()}::BLOCKS,",
        f"    {len(profile.text_blocks)},",
        f"    profile_{ident.lower()}::REGS,",
        f"    {len(profile.registers)},",
        "};",
        "",
        "}  // namespace vedirect_emu",
        "",
    ]
    return "\n".join(lines)


def generate_all(out_dir: Path) -> list[Path]:
    out_dir.mkdir(parents=True, exist_ok=True)
    written = []
    names = list_profiles()
    for name in names:
        path = out_dir / f"{name}.h"
        path.write_text(render(load_profile(name)))
        written.append(path)
    index = out_dir / "all.h"
    table = "".join(f"    &PROFILE_{identifier(n)},\n" for n in names)
    index.write_text(
        "#pragma once\n// Generated, do not edit.\n"
        + "".join(f'#include "{n}.h"\n' for n in names)
        + f"\nnamespace vedirect_emu {{\n\nstatic const ProfileDef *const ALL_PROFILES[] = {{\n{table}}};\n\n}}  // namespace vedirect_emu\n"
    )
    written.append(index)
    return written


YAML_TEMPLATE = """\
# Generated from tools/vedirect_hex/profiles/{device}.yaml
# by `python -m tools.vedirect_hex gen-emulator`. Do not edit.
#
# {name} (0x{product_id:04X}), VE.Direct Text-mode and HEX-mode emulator.
# Connect GPIO4 (TX) to the RX of the ESP under test, GPIO5 (RX) to its TX, and GND.
# Home Assistant action `set_register` changes a raw register value at runtime;
# registers marked async are then sent as :A frames while HEX traffic is active.
substitutions:
  name: {hostname}
  tx_pin: GPIO4
  rx_pin: GPIO5

esphome:
  name: ${{name}}
  includes:
    - emulator/hex_emulator.h
    - emulator/profiles/{device}.h

esp8266:
  board: d1_mini

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
  min_auth_mode: WPA2

ota:
  platform: esphome

logger:
  level: DEBUG

api:
  reboot_timeout: 0s
  actions:
    - action: set_register
      variables:
        register_id: int
        value: int
      then:
        - lambda: |-
            auto *device = vedirect_emu::instance();
            if (device == nullptr || !device->update_int(register_id, value, millis()))
              ESP_LOGW("emulator", "Cannot set register 0x%04X", register_id);

uart:
  id: uart_bus
  baud_rate: 19200
  tx_pin: ${{tx_pin}}
  rx_pin: ${{rx_pin}}

interval:
  - interval: 10ms
    then:
      - lambda: |-
          auto *&device = vedirect_emu::instance();
          if (device == nullptr) {{
            device = new vedirect_emu::HexDevice(vedirect_emu::PROFILE_{ident},
                [](const uint8_t *data, size_t len) {{ id(uart_bus).write_array(data, len); }});
            device->set_frame_logger([](const char *direction, const std::string &frame) {{
              ESP_LOGD("emulator", "%s %s", direction, frame.c_str());
            }});
          }}
          const uint32_t now = millis();
          uint8_t c;
          while (id(uart_bus).available() > 0 && id(uart_bus).read_byte(&c))
            device->receive(c, now);
          device->loop(now);

sensor:
  - platform: template
    name: NVM writes
    accuracy_decimals: 0
    update_interval: 10s
    lambda: |-
      auto *device = vedirect_emu::instance();
      return device == nullptr ? 0.0f : static_cast<float>(device->nvm_writes());
"""


def render_yaml(profile: Profile) -> str:
    return YAML_TEMPLATE.format(
        hostname=f"hex-{profile.device}"[:31],  # ESPHome limit
        device=profile.device,
        name=profile.name,
        product_id=profile.product_id,
        ident=identifier(profile.device),
    )


def generate_yaml_all(out_dir: Path) -> list[Path]:
    written = []
    for name in list_profiles():
        path = out_dir / f"fake-hex-{name}.yaml"
        path.write_text(render_yaml(load_profile(name)))
        written.append(path)
    return written
