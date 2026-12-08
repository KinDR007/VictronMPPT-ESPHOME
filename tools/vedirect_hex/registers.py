"""Register types and device profiles (format: tools/vedirect_hex/README.md)."""

from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path

import yaml

PROFILE_DIR = Path(__file__).parent / "profiles"

# type -> (size in bytes or None for variable, signed)
TYPES: dict[str, tuple[int | None, bool]] = {
    "un8": (1, False),
    "sn8": (1, True),
    "un16": (2, False),
    "sn16": (2, True),
    "un24": (3, False),
    "un32": (4, False),
    "sn32": (4, True),
    "string": (None, False),
    "bytes": (None, False),
}
ACCESS = ("r", "rw", "w")
# Product families, used to group the register presets of the component
FAMILIES = ("mppt", "bmv", "inverter", "orion", "charger")
TEXT_MODES = ("always", "suspend")

RawValue = int | str | bytes


class ProfileError(ValueError):
    """Raised for an invalid profile."""


def value_range(type_: str) -> tuple[int, int]:
    size, signed = TYPES[type_]
    if size is None:
        raise ProfileError(f"type {type_} has no numeric range")
    bits = size * 8
    return (
        (-(1 << (bits - 1)), (1 << (bits - 1)) - 1) if signed else (0, (1 << bits) - 1)
    )


def encode_value(type_: str, value: RawValue) -> bytes:
    if type_ not in TYPES:
        raise ProfileError(f"unknown type {type_}")
    size, signed = TYPES[type_]
    if type_ == "string":
        return value.encode("ascii") if isinstance(value, str) else bytes(value)
    if type_ == "bytes":
        return bytes.fromhex(value) if isinstance(value, str) else bytes(value)
    if not isinstance(value, int):
        raise ProfileError(f"{type_} needs an integer, got {value!r}")
    low, high = value_range(type_)
    if not low <= value <= high:
        raise ProfileError(f"{value} out of range for {type_}")
    return value.to_bytes(size, "little", signed=signed)


def decode_value(type_: str, data: bytes) -> RawValue:
    size, signed = TYPES[type_]
    if type_ == "string":
        return data.decode("ascii", errors="replace")
    if type_ == "bytes":
        return data
    if len(data) != size:
        raise ProfileError(f"{type_} needs {size} bytes, got {len(data)}")
    return int.from_bytes(data, "little", signed=signed)


@dataclass
class Register:
    id: int
    name: str
    type: str
    access: str
    value: RawValue
    scale: float = 1
    unit: str = ""
    nvm: bool = False
    min: int | None = None
    max: int | None = None
    # One more accepted raw value outside min/max (0 = disabled next to a range)
    also: int | None = None
    # Every raw value is a measurement or setting, the "not available" marker (0xFFFF) included
    available_all: bool = False
    # Bits of the value that carry the enum, the others are kept when writing
    mask: int | None = None
    async_: bool = False
    doc: str = ""
    # Enum labels {raw: label} for select / text sensor presets
    options: dict[int, str] = field(default_factory=dict)

    @property
    def size(self) -> int | None:
        return TYPES[self.type][0]

    @property
    def writable(self) -> bool:
        return self.access in ("rw", "w")

    def encode(self, value: RawValue | None = None) -> bytes:
        return encode_value(self.type, self.value if value is None else value)

    def decode(self, data: bytes) -> RawValue:
        return decode_value(self.type, data)

    def in_limits(self, raw: RawValue) -> bool:
        if not isinstance(raw, int):
            return True
        if raw == self.also:
            return True
        return (self.min is None or raw >= self.min) and (
            self.max is None or raw <= self.max
        )

    def physical(self, raw: RawValue) -> float | RawValue:
        if isinstance(raw, int) and self.scale != 1:
            return round(raw * self.scale, 6)
        return raw

    def raw_from_physical(self, value: float) -> int:
        return round(value / self.scale)


@dataclass
class Profile:
    device: str
    name: str
    product_id: int
    firmware: int
    source: str
    text_mode: str
    text_period_ms: int
    text_blocks: list[list[tuple[str, str]]]
    registers: list[Register]
    text_suspend_ms: int = 0
    async_ms: int = 0
    async_window_ms: int = 120_000
    verified: bool = True
    family: str = ""
    by_id: dict[int, Register] = field(init=False, repr=False)
    by_name: dict[str, Register] = field(init=False, repr=False)

    def __post_init__(self) -> None:
        self.by_id = {r.id: r for r in self.registers}
        self.by_name = {r.name: r for r in self.registers}

    def register(self, key: int | str) -> Register:
        try:
            return self.by_id[key] if isinstance(key, int) else self.by_name[key]
        except KeyError:
            raise KeyError(f"{self.device}: no register {key!r}") from None


def _register_from_dict(data: dict, device: str) -> Register:
    missing = {"id", "name", "type", "access", "value"} - data.keys()
    if missing:
        raise ProfileError(
            f"{device}: register {data.get('id', '?')} lacks {sorted(missing)}"
        )
    reg = Register(
        id=data["id"],
        name=data["name"],
        type=data["type"],
        access=data["access"],
        value=data["value"],
        scale=data.get("scale", 1),
        unit=data.get("unit", ""),
        nvm=data.get("nvm", False),
        min=data.get("min"),
        max=data.get("max"),
        also=data.get("also"),
        available_all=data.get("available_all", False),
        mask=data.get("mask"),
        async_=data.get("async", False),
        doc=data.get("doc", ""),
        options=dict(data.get("options", {})),
    )
    where = f"{device}: register 0x{reg.id:04X} {reg.name}"
    if not 0 <= reg.id <= 0xFFFF:
        raise ProfileError(f"{where}: id out of range")
    if reg.type not in TYPES:
        raise ProfileError(f"{where}: unknown type {reg.type}")
    if reg.access not in ACCESS:
        raise ProfileError(f"{where}: access must be one of {ACCESS}")
    try:
        reg.encode()
    except (ProfileError, ValueError, UnicodeEncodeError) as err:
        raise ProfileError(f"{where}: {err}") from None
    if reg.size is not None:
        low, high = value_range(reg.type)
        for limit in (reg.min, reg.max, reg.also):
            if limit is not None and not low <= limit <= high:
                raise ProfileError(
                    f"{where}: limit {limit} out of range for {reg.type}"
                )
    if not reg.in_limits(reg.value):
        raise ProfileError(f"{where}: value {reg.value} outside min/max")
    if reg.options:
        if reg.size is None:
            raise ProfileError(f"{where}: options need a numeric type")
        low, high = value_range(reg.type)
        for raw, label in reg.options.items():
            if (
                not isinstance(raw, int)
                or not low <= raw <= high
                or not isinstance(label, str)
            ):
                raise ProfileError(f"{where}: invalid option {raw!r}: {label!r}")
            if reg.mask is not None and raw & ~reg.mask:
                raise ProfileError(f"{where}: option {raw} has bits outside the mask")
    if reg.mask is not None and not reg.options:
        raise ProfileError(f"{where}: mask needs options")
    return reg


def load_profile(source: str | Path) -> Profile:
    """Loads a profile by device name (from PROFILE_DIR) or by path."""
    path = Path(source)
    if not path.suffix:
        path = PROFILE_DIR / f"{source}.yaml"
    data = yaml.safe_load(path.read_text())
    device = data.get("device", path.stem)
    for key in ("device", "name", "product_id", "firmware", "source", "text", "hex"):
        if key not in data:
            raise ProfileError(f"{path.name}: missing '{key}'")
    if device != path.stem:
        raise ProfileError(
            f"{path.name}: device '{device}' does not match the file name"
        )
    if data.get("family", "") not in ("", *FAMILIES):
        raise ProfileError(f"{device}: family must be one of {FAMILIES}")
    text, hex_ = data["text"], data["hex"]
    if text.get("mode") not in TEXT_MODES:
        raise ProfileError(f"{device}: text.mode must be one of {TEXT_MODES}")
    blocks = [
        [(str(label), str(value)) for label, value in block]
        for block in text.get("blocks", [])
    ]
    registers = [_register_from_dict(r, device) for r in hex_.get("registers", [])]
    for attr in ("id", "name"):
        seen: set = set()
        for reg in registers:
            key = getattr(reg, attr)
            if key in seen:
                raise ProfileError(f"{device}: duplicate register {attr} {key}")
            seen.add(key)
    return Profile(
        device=device,
        name=data["name"],
        product_id=data["product_id"],
        firmware=data["firmware"],
        source=data["source"],
        verified=data.get("verified", True),
        family=data.get("family", ""),
        text_mode=text["mode"],
        text_period_ms=text.get("period_ms", 1000),
        text_suspend_ms=text.get("suspend_ms", 0),
        text_blocks=blocks,
        registers=registers,
        async_ms=hex_.get("async_ms", 0),
        async_window_ms=hex_.get("async_window_ms", 120_000),
    )


def list_profiles() -> list[str]:
    return sorted(p.stem for p in PROFILE_DIR.glob("*.yaml"))
