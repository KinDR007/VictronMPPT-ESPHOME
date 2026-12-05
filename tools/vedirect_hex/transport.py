"""Serial and pseudo-terminal transport for the simulator and the host client."""

from __future__ import annotations

from collections.abc import Callable, Iterator
from contextlib import contextmanager
import os
import time

import serial

from . import protocol, stream
from .simulator import Simulator

BAUD_RATE = 19200
TICK_S = 0.005


def now_ms() -> int:
    return int(time.monotonic() * 1000)


@contextmanager
def open_port(port: str, baud: int = BAUD_RATE) -> Iterator[serial.Serial]:
    with serial.serial_for_url(port, baudrate=baud, timeout=0) as ser:
        yield ser


def open_pty() -> tuple[int, str]:
    """Creates a pseudo terminal; returns the master fd and the slave path a
    client opens, e.g. ``python -m tools.vedirect_hex monitor /dev/ttys004``."""
    master, slave = os.openpty()
    os.set_blocking(master, False)
    return master, os.ttyname(slave)


def serve(
    sim: Simulator,
    read: Callable[[], bytes],
    write: Callable[[bytes], object],
    on_traffic: Callable[[str, bytes], None] | None = None,
    stop: Callable[[], bool] = lambda: False,
) -> None:
    """Runs the simulator loop until stop() returns True."""
    while not stop():
        data = read()
        t = now_ms()
        if data:
            if on_traffic:
                on_traffic("rx", data)
            sim.receive(data, t)
        out = sim.poll(t)
        if out:
            if on_traffic:
                on_traffic("tx", out)
            write(out)
        time.sleep(TICK_S)


class HexClient:
    """Host side: sends HEX commands and waits for the matching response while
    text blocks and asynchronous messages keep arriving."""

    def __init__(
        self, ser: serial.Serial, on_event: Callable[[stream.Event], None] | None = None
    ):
        self.ser = ser
        self.parser = stream.StreamParser()
        self.on_event = on_event

    def request(
        self, frame: protocol.Frame, timeout_s: float = 1.0, retries: int = 2
    ) -> protocol.Frame | None:
        for _ in range(retries + 1):
            self.ser.write(frame.encode())
            response = self._wait_for(frame, timeout_s)
            if response is not None:
                return response
        return None

    def _wait_for(
        self, request: protocol.Frame, timeout_s: float
    ) -> protocol.Frame | None:
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            data = self.ser.read(256)
            if not data:
                time.sleep(TICK_S)
                continue
            for event in self.parser.feed(data):
                if self.on_event:
                    self.on_event(event)
                if isinstance(event, stream.HexFrame) and matches(request, event.frame):
                    return event.frame
        return None


def matches(request: protocol.Frame, response: protocol.Frame) -> bool:
    """True if ``response`` answers ``request``."""
    cmd = request.command
    rsp = response.command
    if rsp in (protocol.Response.ERROR, protocol.Response.UNKNOWN):
        return True
    if cmd in (protocol.Command.GET, protocol.Command.SET):
        return (
            rsp == cmd
            and len(response.payload) >= 3
            and response.register_id == request.register_id
        )
    if cmd == protocol.Command.PING:
        return rsp == protocol.Response.PING
    if cmd in (protocol.Command.APP_VERSION, protocol.Command.PRODUCT_ID):
        return rsp == protocol.Response.DONE
    return False
