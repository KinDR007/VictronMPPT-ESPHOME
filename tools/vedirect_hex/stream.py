"""Text-mode block encoder and a parser for the mixed Text/HEX byte stream.

A device may interrupt a text block with a HEX frame (``:...\\n``), e.g. an
asynchronous message. The parser handles the HEX frame separately and resumes
the text block afterwards; HEX bytes are excluded from the text checksum.
"""

from __future__ import annotations

from collections.abc import Iterable, Iterator
from dataclasses import dataclass, field

from . import protocol

CHECKSUM_LABEL = "Checksum"
MAX_FIELD_LENGTH = 64


def encode_block(fields: Iterable[tuple[str, str]]) -> bytes:
    """Encodes a text block as a device sends it: ``\\r\\n<label>\\t<value>``
    per field, then ``\\r\\nChecksum\\t`` and the byte that makes the modulo-256
    sum of the block zero."""
    raw = b"".join(
        b"\r\n" + label.encode() + b"\t" + value.encode() for label, value in fields
    )
    raw += b"\r\n" + CHECKSUM_LABEL.encode() + b"\t"
    return raw + bytes([(-sum(raw)) & 0xFF])


@dataclass
class TextBlock:
    fields: list[tuple[str, str]]
    valid: bool


@dataclass
class HexFrame:
    frame: protocol.Frame
    raw: bytes


@dataclass
class HexError:
    raw: bytes
    reason: str


Event = TextBlock | HexFrame | HexError


@dataclass
class StreamParser:
    """Incremental parser: feed() bytes, get events."""

    _state: str = "idle"  # idle | label | value | checksum
    _label: bytearray = field(default_factory=bytearray)
    _value: bytearray = field(default_factory=bytearray)
    _fields: list[tuple[str, str]] = field(default_factory=list)
    _checksum: int = 0
    _hex: bytearray | None = None

    def feed(self, data: bytes) -> Iterator[Event]:
        for byte in data:
            event = self._feed_byte(byte)
            if event is not None:
                yield event

    def _feed_byte(self, byte: int) -> Event | None:
        if self._hex is not None:
            if byte == protocol.FRAME_END:
                raw = bytes(self._hex)
                self._hex = None
                try:
                    return HexFrame(protocol.decode(raw), raw + b"\n")
                except protocol.FrameError as err:
                    return HexError(raw + b"\n", str(err))
            self._hex.append(byte)
            if len(self._hex) > 2 * 255 + 4:
                raw = bytes(self._hex)
                self._hex = None
                return HexError(raw, "frame too long")
            return None
        # The checksum byte of a text block may be ':' itself
        if byte == protocol.FRAME_START and self._state != "checksum":
            self._hex = bytearray(b":")
            return None

        self._checksum = (self._checksum + byte) & 0xFF
        if self._state == "checksum":
            block = TextBlock(self._fields, self._checksum == 0)
            self._reset_block()
            return block
        if self._state == "idle":
            if byte in (0x0D, 0x0A):
                return None
            self._state = "label"
        if self._state == "label":
            if byte == 0x09:
                if self._label.decode(errors="replace") == CHECKSUM_LABEL:
                    self._state = "checksum"
                else:
                    self._state = "value"
            elif len(self._label) < MAX_FIELD_LENGTH:
                self._label.append(byte)
            return None
        # value
        if byte in (0x0D, 0x0A):
            self._fields.append(
                (
                    self._label.decode(errors="replace"),
                    self._value.decode(errors="replace"),
                )
            )
            self._label.clear()
            self._value.clear()
            self._state = "idle"
        elif len(self._value) < MAX_FIELD_LENGTH:
            self._value.append(byte)
        return None

    def _reset_block(self) -> None:
        self._state = "idle"
        self._label.clear()
        self._value.clear()
        self._fields = []
        self._checksum = 0
