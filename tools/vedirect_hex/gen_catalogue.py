"""Generates components/victron/hex_registers.py, the register presets of the
ESPHome component, from the device profiles (grouped by profile family)."""

from __future__ import annotations

from pathlib import Path
import pprint
import subprocess
import sys

from .registers import FAMILIES, ProfileError, Register, list_profiles, load_profile

ROOT = Path(__file__).resolve().parents[2]
CATALOGUE = ROOT / "components" / "victron" / "hex_registers.py"

# Profile units -> Home Assistant units
UNITS = {"degC": "°C", "minute": "min", "hours": "h"}
# Absolute units shown in another unit: (unit, offset added after scaling)
CONVERTED_UNITS = {"K": ("°C", -273.15)}

# Types the component can bind to entities
COMPONENT_TYPES = ("un8", "sn8", "un16", "sn16", "un24", "un32", "sn32", "string")

HEADER = '''\
"""VE.Direct HEX register presets per product family.

Generated from tools/vedirect_hex/profiles by
`python -m tools.vedirect_hex gen-catalogue`. Do not edit by hand.

Keys: register, type, access (r, rw, w), optional scale, offset (physical =
raw * scale + offset), unit, nvm, min and max (raw limits), also (one more
valid raw value), available_all (0xFFFF and similar is a value, not "not
available"), mask (bits of the enum, other bits are kept when writing) and
options ({raw: label}). See docs/hex-mode.md.
"""

'''


def entry(reg: Register) -> dict:
    data: dict = {"register": reg.id, "type": reg.type, "access": reg.access}
    if reg.scale != 1:
        data["scale"] = reg.scale
    if reg.unit in CONVERTED_UNITS:
        data["unit"], data["offset"] = CONVERTED_UNITS[reg.unit]
    elif reg.unit:
        data["unit"] = UNITS.get(reg.unit, reg.unit)
    if reg.nvm:
        data["nvm"] = True
    if reg.min is not None:
        data["min"] = reg.min
    if reg.max is not None:
        data["max"] = reg.max
    if reg.also is not None:
        data["also"] = reg.also
    if reg.available_all:
        data["available_all"] = True
    if reg.mask is not None:
        data["mask"] = reg.mask
    if reg.options:
        data["options"] = dict(sorted(reg.options.items()))
    return data


def build() -> tuple[dict[str, dict[str, dict]], dict[str, list[str]]]:
    """Presets per family and the devices each family was built from."""
    presets: dict[str, dict[str, dict]] = {family: {} for family in FAMILIES}
    sources: dict[str, list[str]] = {family: [] for family in FAMILIES}
    for name in list_profiles():
        profile = load_profile(name)
        if not profile.family:
            raise ProfileError(f"{name}: profile has no family")
        sources[profile.family].append(name)
        family = presets[profile.family]
        for reg in profile.registers:
            if reg.type not in COMPONENT_TYPES:
                continue
            data = entry(reg)
            known = family.get(reg.name)
            if known is not None and known != data:
                raise ProfileError(
                    f"{name}: preset {profile.family}/{reg.name} differs from another profile"
                )
            family[reg.name] = data
    return {f: dict(sorted(p.items())) for f, p in presets.items()}, sources


def render() -> str:
    presets, sources = build()
    body = "".join(
        f"# {family}: {', '.join(devices)}\n" for family, devices in sources.items()
    )
    text = pprint.pformat(presets, width=100, sort_dicts=False)
    # Register ids read better in hex
    lines = []
    for line in text.splitlines():
        if "'register': " in line:
            head, _, tail = line.partition("'register': ")
            number, sep, rest = tail.partition(",")
            if number.strip().rstrip("}").isdigit():
                digits = number.strip().rstrip("}")
                line = f"{head}'register': 0x{int(digits):04X}{number.strip()[len(digits) :]}{sep}{rest}"
        lines.append(line)
    return HEADER + body + "PRESETS = " + "\n".join(lines) + "\n"


def generate(path: Path = CATALOGUE) -> Path:
    """Writes the catalogue formatted like the rest of the component (ruff, pyproject.toml)."""
    path.write_text(render(), encoding="utf-8")
    subprocess.run(
        [
            sys.executable,
            "-m",
            "ruff",
            "format",
            "--quiet",
            "--config",
            str(ROOT / "pyproject.toml"),
            str(path),
        ],
        check=True,
    )
    return path
