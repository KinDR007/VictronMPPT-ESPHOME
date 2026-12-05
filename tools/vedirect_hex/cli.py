"""Debug command line for VE.Direct HEX.

Run from the repository root: ``python -m tools.vedirect_hex <command> --help``.
"""

from __future__ import annotations

import argparse
import contextlib
import logging
import os
from pathlib import Path
import signal
import sys
import time

from . import protocol, stream
from .registers import Profile, Register, list_profiles, load_profile
from .simulator import Faults, Simulator


def _int(text: str) -> int:
    return int(text, 0)


def _profile(name: str | None) -> Profile | None:
    return load_profile(name) if name else None


def _format_register(reg: Register | None, reg_id: int, data: bytes) -> str:
    if reg is None:
        return f"0x{reg_id:04X} = {data.hex().upper() or '-'}"
    if not data:
        return f"0x{reg_id:04X} {reg.name} = -"
    raw = reg.decode(data)
    phys = reg.physical(raw)
    unit = f" {reg.unit}" if reg.unit else ""
    raw_text = f" (raw {raw})" if phys != raw else ""
    return f"0x{reg_id:04X} {reg.name} = {phys}{unit}{raw_text}"


def describe_frame(
    frame: protocol.Frame, profile: Profile | None, from_device: bool | None = None
) -> str:
    text = protocol.describe(frame, from_device)
    if (
        profile
        and frame.command
        in (protocol.Command.GET, protocol.Command.SET, protocol.Command.ASYNC)
        and len(frame.payload) >= 3
    ):
        reg = profile.by_id.get(frame.register_id)
        text += "  ->  " + _format_register(reg, frame.register_id, frame.value)
    return text


def _print_event(event: stream.Event, profile: Profile | None, raw: bool) -> None:
    stamp = time.strftime("%H:%M:%S")
    if isinstance(event, stream.TextBlock):
        status = "OK " if event.valid else "BAD"
        fields = " ".join(f"{label}={value}" for label, value in event.fields)
        print(f"{stamp} TEXT {status} {fields}")
    elif isinstance(event, stream.HexFrame):
        suffix = f"   [{event.raw.decode().strip()}]" if raw else ""
        print(
            f"{stamp} HEX  {describe_frame(event.frame, profile, from_device=True)}{suffix}"
        )
    else:
        print(f"{stamp} HEX! {event.reason}: {event.raw!r}")


# ── Offline commands ──────────────────────────────────────────────────────
def cmd_encode(args: argparse.Namespace) -> int:
    print(
        protocol.Frame(args.command, bytes.fromhex(args.payload or ""))
        .encode()
        .decode(),
        end="",
    )
    return 0


def cmd_decode(args: argparse.Namespace) -> int:
    profile = _profile(args.profile)
    status = 0
    for line in args.frames:
        try:
            print(f"{line}  {describe_frame(protocol.decode(line), profile)}")
        except protocol.FrameError as err:
            print(f"{line}  INVALID: {err}")
            status = 1
    return status


def cmd_frame(args: argparse.Namespace) -> int:
    """Builds a GET/SET frame, scaling the value with the profile when given."""
    profile = _profile(args.profile)
    reg_id, value = _resolve(profile, args.register, args.value, args.type, args.raw)
    frame = protocol.get(reg_id) if value is None else protocol.set_(reg_id, value)
    print(frame.encode().decode(), end="")
    return 0


def _resolve(
    profile: Profile | None, key: str, value: str | None, type_: str | None, raw: bool
):
    try:
        reg_id = _int(key)
        reg = profile.by_id.get(reg_id) if profile else None
    except ValueError:
        if profile is None or key not in profile.by_name:
            raise SystemExit(f"unknown register {key!r}") from None
        reg = profile.by_name[key]
        reg_id = reg.id
    if value is None:
        return reg_id, None
    if reg is None:
        if type_ is None:
            raise SystemExit("--type is required without a profile")
        reg = Register(reg_id, "?", type_, "rw", 0)
    if reg.type == "string":
        return reg_id, reg.encode(value)
    if reg.type == "bytes":
        return reg_id, bytes.fromhex(value)
    number = _int(value) if raw else reg.raw_from_physical(float(value))
    return reg_id, reg.encode(number)


def cmd_profiles(args: argparse.Namespace) -> int:
    for name in list_profiles():
        p = load_profile(name)
        flag = "" if p.verified else "  (unverified)"
        print(
            f"{name:32} 0x{p.product_id:04X}  {len(p.registers):3} registers  {p.name}{flag}"
        )
    return 0


def cmd_registers(args: argparse.Namespace) -> int:
    p = load_profile(args.profile)
    for reg in p.registers:
        scale = f"x{reg.scale:g}" if reg.scale != 1 else ""
        flags = ("NVM " if reg.nvm else "") + ("ASYNC" if reg.async_ else "")
        phys = reg.physical(reg.value)
        print(
            f"0x{reg.id:04X} {reg.name:42} {reg.type:6} {reg.access:2} {scale:7} {phys!s:>12} {reg.unit:4} {flags}"
        )
    return 0


def cmd_replay(args: argparse.Namespace) -> int:
    """Decodes a captured byte stream (raw binary file)."""
    profile = _profile(args.profile)
    parser = stream.StreamParser()
    for event in parser.feed(Path(args.file).read_bytes()):
        _print_event(event, profile, args.raw)
    return 0


def cmd_gen_emulator(args: argparse.Namespace) -> int:
    from .gen_emulator import generate_all, generate_yaml_all

    out = Path(args.out)
    for path in [*generate_all(out / "emulator" / "profiles"), *generate_yaml_all(out)]:
        print(path)
    return 0


def cmd_gen_catalogue(args: argparse.Namespace) -> int:
    from .gen_catalogue import generate

    print(generate(Path(args.out)))
    return 0


# ── Live commands ─────────────────────────────────────────────────────────
def _client(args: argparse.Namespace, profile: Profile | None):
    from .transport import HexClient, open_port

    ctx = open_port(args.port, args.baud)
    ser = ctx.__enter__()
    on_event = (lambda e: _print_event(e, profile, True)) if args.verbose else None
    return ctx, HexClient(ser, on_event)


def _request(
    args: argparse.Namespace,
    frame: protocol.Frame,
    profile: Profile | None,
    explain=None,
) -> int:
    ctx, client = _client(args, profile)
    try:
        if args.verbose:
            print(f">> {frame}  {describe_frame(frame, profile, from_device=False)}")
        response = client.request(frame, args.timeout, args.retries)
    finally:
        ctx.__exit__(None, None, None)
    if response is None:
        print("no response", file=sys.stderr)
        return 2
    text = describe_frame(response, profile, from_device=True)
    if explain and response.command == protocol.Response.DONE:
        text += f"  ({explain(int.from_bytes(response.payload, 'little'))})"
    print(f"<< {response}  {text}")
    failed = response.command in (protocol.Response.ERROR, protocol.Response.UNKNOWN)
    if response.command in (protocol.Command.GET, protocol.Command.SET):
        failed = bool(response.flags)
    return 1 if failed else 0


def cmd_ping(args: argparse.Namespace) -> int:
    return _request(args, protocol.ping(), None)


def cmd_version(args: argparse.Namespace) -> int:
    return _request(args, protocol.app_version(), None, protocol.describe_version)


def cmd_product_id(args: argparse.Namespace) -> int:
    return _request(
        args, protocol.product_id(), None, lambda pid: f"product id 0x{pid:04X}"
    )


def cmd_get(args: argparse.Namespace) -> int:
    profile = _profile(args.profile)
    reg_id, _ = _resolve(profile, args.register, None, None, True)
    return _request(args, protocol.get(reg_id), profile)


def cmd_set(args: argparse.Namespace) -> int:
    profile = _profile(args.profile)
    reg_id, value = _resolve(profile, args.register, args.value, args.type, args.raw)
    if profile and reg_id in profile.by_id and profile.by_id[reg_id].nvm:
        print(
            f"note: 0x{reg_id:04X} is stored in NVM, avoid frequent writes",
            file=sys.stderr,
        )
    return _request(args, protocol.set_(reg_id, value), profile)


def cmd_dump(args: argparse.Namespace) -> int:
    """Reads every register of a profile from the device."""
    profile = load_profile(args.profile)
    ctx, client = _client(args, profile)
    missing = 0
    try:
        for reg in profile.registers:
            if reg.access == "w":
                continue
            rsp = client.request(protocol.get(reg.id), args.timeout, args.retries)
            if rsp is None or rsp.command != protocol.Response.GET:
                print(f"0x{reg.id:04X} {reg.name}: no response")
                missing += 1
            elif rsp.flags:
                print(f"0x{reg.id:04X} {reg.name}: {rsp.flags!r}")
                missing += 1
            else:
                print(_format_register(reg, reg.id, rsp.value))
    finally:
        ctx.__exit__(None, None, None)
    return 1 if missing else 0


def cmd_monitor(args: argparse.Namespace) -> int:
    """Prints decoded text blocks and HEX frames; --capture saves raw bytes."""
    from .transport import open_port

    profile = _profile(args.profile)
    parser = stream.StreamParser()
    deadline = time.monotonic() + args.duration if args.duration else None
    with contextlib.ExitStack() as stack:
        capture = (
            stack.enter_context(Path(args.capture).open("wb")) if args.capture else None
        )
        try:
            ser = stack.enter_context(open_port(args.port, args.baud))
            if args.keepalive:
                ser.write(protocol.ping().encode())
            while deadline is None or time.monotonic() < deadline:
                data = ser.read(256)
                if not data:
                    time.sleep(0.01)
                    continue
                if capture:
                    capture.write(data)
                for event in parser.feed(data):
                    _print_event(event, profile, args.raw)
        except KeyboardInterrupt:
            pass
    return 0


def cmd_simulate(args: argparse.Namespace) -> int:
    from . import transport

    logging.basicConfig(
        level=logging.DEBUG if args.verbose else logging.INFO, format="%(message)s"
    )
    profile = load_profile(args.profile)
    faults = Faults(args.corrupt_every, args.drop_every, args.delay_ms)
    sim = Simulator(profile, faults)
    parser = stream.StreamParser()

    def on_traffic(direction: str, data: bytes) -> None:
        if not args.verbose:
            return
        for event in parser.feed(data) if direction == "tx" else ():
            if not isinstance(event, stream.TextBlock):
                _print_event(event, profile, True)
        if direction == "rx":
            for line in data.decode(errors="replace").splitlines():
                if line.strip():
                    print(f">> {line.strip()}")

    # SIGTERM (kill, service managers) ends the loop like Ctrl+C
    signal.signal(signal.SIGTERM, lambda *_: (_ for _ in ()).throw(KeyboardInterrupt()))
    print(f"Simulating {profile.name} (0x{profile.product_id:04X})")
    try:
        if args.port:
            with transport.open_port(args.port, args.baud) as ser:
                transport.serve(sim, lambda: ser.read(256), ser.write, on_traffic)
        else:
            master, slave = transport.open_pty()
            print(f"Pseudo terminal: {slave}")

            def read() -> bytes:
                try:
                    return os.read(master, 256)
                except BlockingIOError:
                    return b""

            def write(data: bytes) -> None:
                # Like a UART without a listener: bytes nobody reads are lost
                try:
                    os.write(master, data)
                except (BlockingIOError, OSError):
                    sim.stats["tx_dropped"] += 1

            transport.serve(sim, read, write, on_traffic)
    except KeyboardInterrupt:
        pass
    print(
        f"stats: {dict(sim.stats)}  nvm writes: { {f'0x{k:04X}': v for k, v in sim.nvm_writes.items()} }"
    )
    return 0


# ── Parser ────────────────────────────────────────────────────────────────
def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="python -m tools.vedirect_hex", description=__doc__
    )
    sub = parser.add_subparsers(dest="cmd", required=True)

    def add(
        name: str, func, help_: str, live: bool = False, profile: bool = False
    ) -> argparse.ArgumentParser:
        p = sub.add_parser(name, help=help_, description=help_)
        p.set_defaults(func=func)
        if live:
            p.add_argument(
                "port",
                help="serial port, pty path or pyserial URL (e.g. socket://host:port)",
            )
            p.add_argument("--baud", type=int, default=19200)
            p.add_argument(
                "--timeout", type=float, default=1.0, help="seconds per attempt"
            )
            p.add_argument("--retries", type=int, default=2)
            p.add_argument(
                "-v", "--verbose", action="store_true", help="print all traffic"
            )
        if profile:
            p.add_argument(
                "--profile", help=f"device profile: {', '.join(list_profiles())}"
            )
        return p

    p = add("encode", cmd_encode, "build a frame from command nibble and payload hex")
    p.add_argument("command", type=_int)
    p.add_argument("payload", nargs="?")

    p = add("decode", cmd_decode, "decode and verify frames", profile=True)
    p.add_argument("frames", nargs="+")

    for name, func, help_ in (
        ("frame", cmd_frame, "build a GET (no value) or SET frame"),
        ("set", cmd_set, "write a register"),
    ):
        p = add(name, func, help_, live=name == "set", profile=True)
        p.add_argument("register", help="id (0xEDF0) or profile register name")
        p.add_argument(
            "value",
            nargs="?" if name == "frame" else None,
            help="physical value, or raw with --raw",
        )
        p.add_argument("--raw", action="store_true", help="value is the raw wire value")
        p.add_argument(
            "--type",
            help="wire type when no profile is given (un16, sn32, string, ...)",
        )

    p = add("get", cmd_get, "read a register", live=True, profile=True)
    p.add_argument("register", help="id (0xEDF0) or profile register name")

    add("ping", cmd_ping, "ping, prints firmware version", live=True)
    add("version", cmd_version, "application version", live=True)
    add("product-id", cmd_product_id, "product id", live=True)

    p = add("dump", cmd_dump, "read all registers of a profile", live=True)
    p.add_argument("--profile", required=True)

    p = add("monitor", cmd_monitor, "decode live traffic", profile=True)
    p.add_argument("port")
    p.add_argument("--baud", type=int, default=19200)
    p.add_argument("--raw", action="store_true", help="also print raw HEX frames")
    p.add_argument("--capture", help="write received bytes to this file")
    p.add_argument("--duration", type=float, help="stop after this many seconds")
    p.add_argument(
        "--keepalive", action="store_true", help="send one ping first to wake HEX mode"
    )

    p = add("replay", cmd_replay, "decode a captured byte stream file", profile=True)
    p.add_argument("file")
    p.add_argument("--raw", action="store_true")

    add("profiles", cmd_profiles, "list device profiles")
    p = add("registers", cmd_registers, "list the registers of a profile")
    p.add_argument("profile")

    p = add(
        "simulate", cmd_simulate, "run a device simulator on a serial port or a new pty"
    )
    p.add_argument("profile")
    p.add_argument("--port", help="serial port (default: create a pseudo terminal)")
    p.add_argument("--baud", type=int, default=19200)
    p.add_argument("--corrupt-every", type=int, default=0, metavar="N")
    p.add_argument("--drop-every", type=int, default=0, metavar="N")
    p.add_argument("--delay-ms", type=int, default=0)
    p.add_argument("-v", "--verbose", action="store_true")

    p = add(
        "gen-emulator",
        cmd_gen_emulator,
        "generate C++ profile headers for the ESPHome emulators",
    )
    p.add_argument("--out", default="tests/hex", help="emulator directory")

    p = add(
        "gen-catalogue",
        cmd_gen_catalogue,
        "generate the register presets of the ESPHome component",
    )
    p.add_argument(
        "--out", default="components/victron/hex_registers.py", help="output file"
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    return args.func(args)
