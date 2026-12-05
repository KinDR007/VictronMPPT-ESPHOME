"""Device side of VE.Direct: answers HEX commands, sends text blocks and
asynchronous HEX messages as configured in a profile.

The simulator is clock driven and transport free: receive() takes bytes from
the host, poll(now_ms) returns the bytes the device sends. serve() in
transport.py connects it to a serial port or pseudo terminal.
"""

from __future__ import annotations

from collections import Counter
from dataclasses import dataclass, field
import logging

from . import protocol, stream
from .protocol import Command, Flags, Frame, Response
from .registers import Profile, ProfileError, RawValue

_LOGGER = logging.getLogger(__name__)

MAX_LINE = 2 * 255 + 4


@dataclass
class Faults:
    """Fault injection to test host robustness."""

    corrupt_every: int = 0  # corrupt the checksum of every n-th HEX response
    drop_every: int = 0  # drop every n-th HEX response
    response_delay_ms: int = 0  # delay HEX responses


@dataclass
class Simulator:
    profile: Profile
    faults: Faults = field(default_factory=Faults)

    def __post_init__(self) -> None:
        self.values: dict[int, RawValue] = {}
        self.nvm_writes: Counter[int] = Counter()
        self.stats: Counter[str] = Counter()
        self._line = bytearray()
        self._in_frame = False
        self._pending: list[tuple[int, bytes]] = []  # (due ms, bytes)
        self._response_count = 0
        self._last_hex_ms: int | None = None
        self._next_text_ms = 0
        self._next_async_ms = 0
        self._now = 0
        self.reset()

    # ── State ──────────────────────────────────────────────────────────────
    def reset(self) -> None:
        """Power-up state: volatile registers back to profile values."""
        for reg in self.profile.registers:
            if not reg.nvm or reg.id not in self.values:
                self.values[reg.id] = reg.value
        self._last_hex_ms = None
        self._next_text_ms = self._now

    def value(self, key: int | str) -> RawValue:
        return self.values[self.profile.register(key).id]

    def update(self, key: int | str, raw: RawValue, now_ms: int | None = None) -> None:
        """Changes a value from the device side (e.g. a scenario step)."""
        if now_ms is not None:
            self._now = now_ms
        reg = self.profile.register(key)
        reg.encode(raw)  # validates type and range
        changed = self.values[reg.id] != raw
        self.values[reg.id] = raw
        if changed and reg.async_ and self.hex_active:
            self._queue(self._now, self._register_frame(Command.ASYNC, reg.id).encode())

    @property
    def hex_active(self) -> bool:
        return (
            self._last_hex_ms is not None
            and self._now - self._last_hex_ms < self.profile.async_window_ms
        )

    @property
    def text_suspended(self) -> bool:
        return (
            self.profile.text_mode == "suspend"
            and self._last_hex_ms is not None
            and self._now - self._last_hex_ms < self.profile.text_suspend_ms
        )

    # ── I/O ────────────────────────────────────────────────────────────────
    def receive(self, data: bytes, now_ms: int) -> None:
        self._now = now_ms
        for byte in data:
            if byte == protocol.FRAME_START:
                self._line = bytearray(b":")
                self._in_frame = True
            elif not self._in_frame:
                continue  # devices ignore anything outside a HEX frame
            elif byte == protocol.FRAME_END:
                self._in_frame = False
                self._handle_line(bytes(self._line))
            elif byte != 0x0D:
                self._line.append(byte)
                if len(self._line) > MAX_LINE:
                    self._in_frame = False
                    self._reply(Frame(Response.ERROR, protocol.FRAME_ERROR_PAYLOAD))

    def poll(self, now_ms: int) -> bytes:
        self._now = now_ms
        out = bytearray()
        if now_ms >= self._next_text_ms:
            self._next_text_ms = now_ms + self.profile.text_period_ms
            if not self.text_suspended:
                for block in self.profile.text_blocks:
                    out += stream.encode_block(block)
                self.stats["text_blocks"] += len(self.profile.text_blocks)
        if self.profile.async_ms and self.hex_active and now_ms >= self._next_async_ms:
            self._next_async_ms = now_ms + self.profile.async_ms
            for reg in self.profile.registers:
                if reg.async_:
                    self._queue(
                        now_ms, self._register_frame(Command.ASYNC, reg.id).encode()
                    )
        due = [item for item in self._pending if item[0] <= now_ms]
        self._pending = [item for item in self._pending if item[0] > now_ms]
        for _, data in due:
            out += data
        return bytes(out)

    # ── Command handling ───────────────────────────────────────────────────
    def _handle_line(self, line: bytes) -> None:
        try:
            frame = protocol.decode(line)
        except protocol.FrameError as err:
            _LOGGER.debug("invalid frame %r: %s", line, err)
            self.stats["frame_errors"] += 1
            self._reply(Frame(Response.ERROR, protocol.FRAME_ERROR_PAYLOAD))
            return
        self._last_hex_ms = self._now
        self.stats[f"cmd_{frame.command:X}"] += 1
        # Products with 24-bit versions answer ping without a version and
        # reject the deprecated App version command (Orion XS document 1.3)
        wide = self.profile.firmware > 0xFFFF
        version = (
            protocol.PING_NO_VERSION
            if wide
            else protocol.encode_version(self.profile.firmware)
        ).to_bytes(2, "little")
        match frame.command:
            case Command.PING:
                self._reply(Frame(Response.PING, version))
            case Command.APP_VERSION if not wide:
                self._reply(Frame(Response.DONE, version))
            case Command.PRODUCT_ID:
                self._reply(
                    Frame(Response.DONE, self.profile.product_id.to_bytes(2, "little"))
                )
            case Command.RESTART:
                self.reset()
            case Command.ENTER_BOOT:
                self._reply(Frame(Response.ERROR, b"\x00\x00"))
            case Command.GET:
                self._handle_get(frame)
            case Command.SET:
                self._handle_set(frame)
            case _:
                self._reply(
                    Frame(Response.UNKNOWN, frame.command.to_bytes(2, "little"))
                )

    def _handle_get(self, frame: Frame) -> None:
        if len(frame.payload) != 3:
            self._reply(Frame(Response.ERROR, protocol.FRAME_ERROR_PAYLOAD))
            return
        reg_id = frame.register_id
        if reg_id not in self.profile.by_id:
            self._reply(
                protocol.register_frame(Response.GET, reg_id, flags=Flags.UNKNOWN_ID)
            )
            return
        self._reply(self._register_frame(Response.GET, reg_id))

    def _handle_set(self, frame: Frame) -> None:
        if len(frame.payload) < 3:
            self._reply(Frame(Response.ERROR, protocol.FRAME_ERROR_PAYLOAD))
            return
        reg_id = frame.register_id
        reg = self.profile.by_id.get(reg_id)
        if reg is None:
            self._reply(
                protocol.register_frame(Response.SET, reg_id, flags=Flags.UNKNOWN_ID)
            )
            return
        if not reg.writable:
            self._reply(
                protocol.register_frame(Response.SET, reg_id, flags=Flags.NOT_SUPPORTED)
            )
            return
        try:
            raw = reg.decode(frame.value)
        except ProfileError:
            raw = None
        if raw is None or not reg.in_limits(raw):
            self._reply(
                protocol.register_frame(
                    Response.SET, reg_id, flags=Flags.PARAMETER_ERROR
                )
            )
            return
        self.values[reg_id] = raw
        if reg.nvm:
            self.nvm_writes[reg_id] += 1
            if self.nvm_writes[reg_id] in (10, 100, 1000):
                _LOGGER.warning(
                    "register 0x%04X %s written %d times: it is stored in NVM",
                    reg_id,
                    reg.name,
                    self.nvm_writes[reg_id],
                )
        self._reply(self._register_frame(Response.SET, reg_id))

    def _register_frame(self, command: int, reg_id: int) -> Frame:
        reg = self.profile.by_id[reg_id]
        return protocol.register_frame(command, reg_id, reg.encode(self.values[reg_id]))

    # ── Output ─────────────────────────────────────────────────────────────
    def _reply(self, frame: Frame) -> None:
        self._response_count += 1
        n = self._response_count
        if self.faults.drop_every and n % self.faults.drop_every == 0:
            self.stats["dropped"] += 1
            return
        data = frame.encode()
        if self.faults.corrupt_every and n % self.faults.corrupt_every == 0:
            # Valid hex characters, wrong sum
            wrong = (protocol.checksum(frame.command, frame.payload) + 1) & 0xFF
            data = data[:-3] + f"{wrong:02X}\n".encode()
            self.stats["corrupted"] += 1
        self._queue(self._now + self.faults.response_delay_ms, data)

    def _queue(self, due_ms: int, data: bytes) -> None:
        self._pending.append((due_ms, data))
