"""VE.Direct HEX frame codec.

Frame on the wire: ``:`` + command nibble + payload bytes as uppercase hex
pairs + checksum byte as hex pair + ``\\n``. The checksum makes the sum of the
command and all payload bytes equal 0x55 (modulo 256). Numbers are little endian.
"""

from __future__ import annotations

from dataclasses import dataclass
from enum import IntEnum, IntFlag
import re

FRAME_START = ord(":")
FRAME_END = ord("\n")
CHECKSUM_BASE = 0x55
FRAME_ERROR_PAYLOAD = b"\xaa\xaa"
# Ping answer of products with 24-bit firmware versions: 0xYFFF, Y = 0b0111 application
PING_NO_VERSION = 0x7FFF


_HEX = re.compile(r"[0-9A-Fa-f]+")


class Command(IntEnum):
    ENTER_BOOT = 0x0
    PING = 0x1
    APP_VERSION = 0x3
    PRODUCT_ID = 0x4
    RESTART = 0x6
    GET = 0x7
    SET = 0x8
    ASYNC = 0xA


class Response(IntEnum):
    DONE = 0x1
    CHECKSUM = 0x2
    UNKNOWN = 0x3
    ERROR = 0x4
    PING = 0x5
    GET = 0x7
    SET = 0x8
    ASYNC = 0xA


class Flags(IntFlag):
    NONE = 0x00
    UNKNOWN_ID = 0x01
    NOT_SUPPORTED = 0x02
    PARAMETER_ERROR = 0x04


class FirmwareType(IntEnum):
    BOOTLOADER = 0b00
    APPLICATION = 0b01
    TESTER = 0b10
    RELEASE_CANDIDATE = 0b11


class FrameError(ValueError):
    """Raised for a malformed HEX frame."""


def checksum(command: int, payload: bytes) -> int:
    return (CHECKSUM_BASE - command - sum(payload)) & 0xFF


@dataclass(frozen=True)
class Frame:
    command: int
    payload: bytes = b""

    def encode(self) -> bytes:
        if not 0 <= self.command <= 0xF:
            raise FrameError(f"command {self.command:#x} is not a nibble")
        body = f"{self.command:X}{self.payload.hex().upper()}"
        return f":{body}{checksum(self.command, self.payload):02X}\n".encode()

    def __str__(self) -> str:
        return self.encode().decode().rstrip("\n")

    # Register frames (GET, SET, ASYNC): uint16 id, uint8 flags, value
    @property
    def register_id(self) -> int:
        self._require_register_layout()
        return int.from_bytes(self.payload[0:2], "little")

    @property
    def flags(self) -> Flags:
        self._require_register_layout()
        return Flags(self.payload[2])

    @property
    def value(self) -> bytes:
        self._require_register_layout()
        return self.payload[3:]

    def _require_register_layout(self) -> None:
        if len(self.payload) < 3:
            raise FrameError(
                f"payload of {len(self.payload)} bytes has no register id and flags"
            )


def decode(line: bytes | str) -> Frame:
    """Decodes one frame. Leading/trailing whitespace and ``\\r`` are ignored."""
    text = line.decode("ascii", errors="replace") if isinstance(line, bytes) else line
    text = text.strip()
    if not text.startswith(":"):
        raise FrameError("frame does not start with ':'")
    body = text[1:]
    # Command nibble plus at least the checksum byte, payload in whole bytes
    if len(body) < 3 or len(body) % 2 == 0:
        raise FrameError(f"invalid frame length {len(body)}")
    if not _HEX.fullmatch(body):
        raise FrameError("non-hex character in frame")
    command = int(body[0], 16)
    raw = bytes.fromhex(body[1:])
    payload, check = raw[:-1], raw[-1]
    expected = checksum(command, payload)
    if check != expected:
        raise FrameError(f"checksum {check:02X}, expected {expected:02X}")
    return Frame(command, payload)


def register_frame(
    command: int, register_id: int, value: bytes = b"", flags: int = 0
) -> Frame:
    return Frame(command, register_id.to_bytes(2, "little") + bytes([flags]) + value)


def get(register_id: int) -> Frame:
    return register_frame(Command.GET, register_id)


def set_(register_id: int, value: bytes) -> Frame:
    return register_frame(Command.SET, register_id, value)


def ping() -> Frame:
    return Frame(Command.PING)


def app_version() -> Frame:
    return Frame(Command.APP_VERSION)


def product_id() -> Frame:
    return Frame(Command.PRODUCT_ID)


def restart() -> Frame:
    return Frame(Command.RESTART)


def encode_version(
    version: int, firmware_type: FirmwareType = FirmwareType.APPLICATION
) -> int:
    """Version word of the ping response: 0x0116 -> 0x4116 (application 1.16)."""
    return (firmware_type << 14) | (version & 0x0FFF)


def describe_version(word: int) -> str:
    """0x4116 -> 'application 1.16', 0xD101 -> 'release candidate D 1.01'."""
    if word & 0x0FFF == 0x0FFF:
        return {0x3: "bootloader", 0x7: "application", 0xB: "tester"}.get(
            word >> 12, "?"
        ) + " (24-bit version, read 0x0102)"
    firmware_type = FirmwareType(word >> 14)
    version = word & 0x0FFF
    text = f"{version >> 8:X}.{version & 0xFF:02X}"
    name = firmware_type.name.lower().replace("_", " ")
    if firmware_type == FirmwareType.RELEASE_CANDIDATE:
        return f"{name} {word >> 12:X} {text}"
    return f"{name} {text}"


def describe(frame: Frame, from_device: bool | None = None) -> str:
    """Human readable summary. ``from_device`` picks the response meaning of
    ambiguous command codes; None guesses from the payload."""
    cmd = frame.command
    payload = frame.payload
    if from_device is None:
        # Host commands carry no payload, except GET (id + flags) and SET
        from_device = (
            cmd in (Response.PING, Response.ERROR, Response.ASYNC)
            or (cmd in (Response.DONE, Response.UNKNOWN) and len(payload) > 0)
            or (
                cmd == Command.GET
                and (len(payload) > 3 or (len(payload) == 3 and payload[2] != 0))
            )
        )
    if cmd in (Command.GET, Command.SET, Command.ASYNC) and len(payload) >= 3:
        name = {Command.GET: "GET", Command.SET: "SET", Command.ASYNC: "ASYNC"}[
            Command(cmd)
        ]
        direction = (
            "rsp"
            if from_device and cmd != Command.ASYNC
            else ("" if cmd == Command.ASYNC else "cmd")
        )
        flags = Flags(payload[2])
        parts = [f"{name} {direction}".strip(), f"reg=0x{frame.register_id:04X}"]
        if flags:
            parts.append(f"flags={flags!r}")
        if frame.value:
            parts.append(f"value={frame.value.hex().upper()}")
        return " ".join(parts)
    if from_device:
        if cmd == Response.PING and len(payload) == 2:
            return f"PING rsp {describe_version(int.from_bytes(payload, 'little'))}"
        if cmd == Response.DONE:
            # Answer to App version or Product Id: the frame alone cannot tell
            return f"DONE value=0x{int.from_bytes(payload, 'little'):04X}"
        if cmd == Response.CHECKSUM:
            return "CHECKSUM error"
        if cmd == Response.UNKNOWN:
            return f"UNKNOWN command {int.from_bytes(payload, 'little'):#x}"
        if cmd == Response.ERROR:
            return (
                "ERROR frame error"
                if payload == FRAME_ERROR_PAYLOAD
                else f"ERROR payload={payload.hex().upper()}"
            )
    try:
        return f"{Command(cmd).name} cmd" + (
            f" payload={payload.hex().upper()}" if payload else ""
        )
    except ValueError:
        return f"command 0x{cmd:X} payload={payload.hex().upper()}"
