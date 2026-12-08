"""The C++ emulator (tests/hex/emulator/hex_emulator.h) must send exactly the
bytes of the Python simulator for the same input, for every profile."""

from pathlib import Path
import shutil
import subprocess

import pytest

from tools.vedirect_hex import protocol
from tools.vedirect_hex.gen_emulator import generate_all, render, render_yaml
from tools.vedirect_hex.registers import list_profiles, load_profile
from tools.vedirect_hex.simulator import Simulator

EMULATOR = Path(__file__).parent / "emulator"
COMPILER = shutil.which("clang++") or shutil.which("g++")
pytestmark = pytest.mark.skipif(COMPILER is None, reason="no C++ compiler")


@pytest.fixture(scope="module")
def driver(tmp_path_factory):
    generate_all(EMULATOR / "profiles")
    binary = tmp_path_factory.mktemp("emulator") / "host_driver"
    # Arduino macros (HEX, DEC, BIN) collide with identifiers only on the target
    flags = [
        "-I",
        str(EMULATOR),
        "-DHEX=16",
        "-DDEC=10",
        "-DBIN=2",
        "-std=c++17",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-O1",
        "-fsanitize=address,undefined",
    ]
    subprocess.run(
        [COMPILER, *flags, str(EMULATOR / "host_driver.cpp"), "-o", str(binary)],
        check=True,
    )
    return binary


def script_for(profile) -> list[str]:
    """Time-stamped input lines covering every command and register."""
    regs = profile.registers
    lines = [
        "0",
        "10 :154",
        "20 :352",
        "30 :451",
        "40 :452",
        "50 :253",
        "60 :7000100",
        "70 :" + "0" * 600,
    ]
    t = 100
    for reg in regs:
        lines.append(f"{t} {protocol.get(reg.id)}")
        t += 5
    for reg in regs:
        data = reg.encode()
        lines.append(f"{t} {protocol.set_(reg.id, data)}")  # same value back
        if reg.also is not None and reg.writable:
            lines.append(f"{t} {protocol.set_(reg.id, reg.encode(reg.also))}")
            if reg.min is not None and reg.min - 1 != reg.also:
                lines.append(f"{t} {protocol.set_(reg.id, reg.encode(reg.min - 1))}")
        if reg.size and reg.max is not None and reg.max < (1 << (8 * reg.size - 1)) - 1:
            lines.append(
                f"{t} {protocol.set_(reg.id, reg.encode(reg.max + 1))}"
            )  # parameter error
        lines.append(
            f"{t} {protocol.set_(reg.id, data + b'\\x00') if reg.size else protocol.set_(reg.id, b'AB')}"
        )
        t += 5
    lines += [f"{t} {protocol.get(0xFFFF)}", f"{t} {protocol.set_(0xFFFF, b'\\x00')}"]
    for reg in regs:
        if reg.async_ and reg.size:
            lines.append(f"{t} ={reg.id:#06x} {0 if reg.value else 1}")
    # Change every writable numeric register, restart, read everything back:
    # NVM values must survive, volatile ones return to their initial value
    for reg in regs:
        if reg.writable and reg.size:
            low = reg.min if reg.min is not None else 0
            high = reg.max if reg.max is not None else low + 1
            new = low if reg.value != low else min(high, low + 1)
            lines.append(f"{t + 2000} {protocol.set_(reg.id, reg.encode(new))}")
    lines.append(f"{t + 3001} :64F")
    lines += [f"{t + 3002} {protocol.get(reg.id)}" for reg in regs]
    lines += [
        f"{t + 1000}",
        f"{t + 3000}",
        f"{t + 3003}",
        f"{t + 9000}",
        f"{t + 200_000}",
    ]
    return lines


def run_python(profile, lines: list[str]) -> bytes:
    sim = Simulator(profile)
    out = bytearray()
    for line in lines:
        now_text, _, arg = line.partition(" ")
        now = int(now_text)
        if arg.startswith("="):
            reg_id, value = arg[1:].split()
            reg = profile.register(int(reg_id, 0))
            raw = int(value, 0)
            low, high = (
                (-(1 << (8 * reg.size - 1)), (1 << (8 * reg.size - 1)) - 1)
                if reg.type.startswith("sn")
                else (0, (1 << (8 * reg.size)) - 1)
            )
            sim.update(reg.id, max(low, min(high, raw)), now)
        elif arg:
            sim.receive(arg.encode() + b"\n", now)
        out += sim.poll(now)
    return bytes(out)


@pytest.mark.parametrize("name", list_profiles())
def test_parity(driver, name):
    profile = load_profile(name)
    lines = script_for(profile)
    result = subprocess.run(
        [str(driver), profile.name],
        input=("\n".join(lines) + "\n").encode(),
        capture_output=True,
        text=False,
        check=True,
        env={"ASAN_OPTIONS": "detect_leaks=0"},
    )
    expected = run_python(profile, lines)
    assert result.stdout == expected


def test_generated_headers_are_current():
    for name in list_profiles():
        path = EMULATOR / "profiles" / f"{name}.h"
        assert path.read_text() == render(load_profile(name)), (
            f"run gen-emulator: {path} is stale"
        )


def test_generated_yaml_is_current():
    for name in list_profiles():
        path = EMULATOR.parent / f"fake-hex-{name}.yaml"
        assert path.read_text() == render_yaml(load_profile(name)), (
            f"run gen-emulator: {path} is stale"
        )
