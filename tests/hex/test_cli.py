"""Debug CLI: offline commands and live commands against the simulator on a
pseudo terminal (end to end through pyserial)."""

import os
from pathlib import Path
import sys
import threading

import pytest

from tools.vedirect_hex import cli, protocol, stream, transport
from tools.vedirect_hex.registers import load_profile
from tools.vedirect_hex.simulator import Simulator

FIXTURE = Path(__file__).parent / "fixtures" / "test-device.yaml"


def run(capsys, *argv):
    code = cli.main(list(argv))
    return code, capsys.readouterr().out


def test_encode(capsys):
    assert run(capsys, "encode", "7", "F0ED00") == (0, ":7F0ED0071\n")


def test_decode(capsys):
    code, out = run(capsys, "decode", ":7F0ED009600DB", ":452")
    assert code == 1
    assert "GET rsp reg=0xEDF0 value=9600" in out
    assert "INVALID" in out


def test_decode_with_profile(capsys):
    code, out = run(
        capsys, "decode", "--profile", "smartsolar-mppt-75-15", ":A0102000543"
    )
    assert code == 0
    assert "0x0201" in out


def test_frame_scaled_and_raw(capsys):
    assert (
        run(
            capsys, "frame", "--profile", str(FIXTURE), "battery_maximum_current", "10"
        )[1]
        == ":8F0ED0064000C\n"
    )
    assert (
        run(capsys, "frame", "0xEDF0", "100", "--raw", "--type", "un16")[1]
        == ":8F0ED0064000C\n"
    )
    assert run(capsys, "frame", "0xEDF0")[1] == ":7F0ED0071\n"


def test_frame_unknown_register(capsys):
    with pytest.raises(SystemExit):
        cli.main(["frame", "no_such_register"])
    assert (
        run(capsys, "frame", "--profile", str(FIXTURE), "0x1234")[1] == ":734120008\n"
    )


def test_frame_needs_type_without_profile():
    with pytest.raises(SystemExit):
        cli.main(["frame", "0xEDF0", "10"])


def test_profiles_and_registers(capsys):
    code, out = run(capsys, "profiles")
    assert code == 0 and "0xA053" in out
    code, out = run(capsys, "registers", "smartsolar-mppt-75-15")
    assert code == 0 and "0xEDF0" in out


def test_replay(capsys, tmp_path):
    capture = tmp_path / "capture.bin"
    capture.write_bytes(stream.encode_block([("V", "12450")]) + b":A0102000543\n:452\n")
    code, out = run(capsys, "replay", str(capture))
    assert code == 0
    assert "TEXT OK  V=12450" in out
    assert "ASYNC reg=0x0201" in out
    assert "HEX! checksum" in out


@pytest.fixture
def device():
    """Simulator serving the fixture profile on a pty; yields the port path."""
    if sys.platform == "win32":
        pytest.skip("no pty")
    sim = Simulator(load_profile(FIXTURE))
    master, port = transport.open_pty()
    stop = threading.Event()

    def read():
        try:
            return os.read(master, 256)
        except (BlockingIOError, OSError):
            return b""

    thread = threading.Thread(target=transport.serve, args=(sim, read, lambda d: os.write(master, d)),
                              kwargs={"stop": stop.is_set}, daemon=True)  # fmt: skip
    thread.start()
    yield port, sim
    stop.set()
    thread.join(1)
    os.close(master)


def test_live_ping(capsys, device):
    port, _ = device
    code, out = run(capsys, "ping", port)
    assert code == 0
    assert "PING rsp application 1.16" in out


def test_live_get_set(capsys, device):
    port, sim = device
    code, out = run(
        capsys, "get", port, "battery_maximum_current", "--profile", str(FIXTURE)
    )
    assert code == 0 and "battery_maximum_current = 15.0 A" in out
    code, out = run(
        capsys, "set", port, "battery_maximum_current", "10", "--profile", str(FIXTURE)
    )
    assert code == 0 and "= 10.0 A" in out
    assert sim.value(0xEDF0) == 100


def test_live_set_rejected(capsys, device):
    port, _ = device
    code, out = run(
        capsys, "set", port, "device_state", "3", "--raw", "--profile", str(FIXTURE)
    )
    assert code == 1
    assert "NOT_SUPPORTED" in out


def test_live_dump(capsys, device):
    port, _ = device
    code, out = run(capsys, "dump", port, "--profile", str(FIXTURE))
    assert code == 0
    assert "serial_number = HQ1942K7LJ8" in out
    assert "clear_history" not in out  # write-only is skipped


def test_live_monitor_and_capture(capsys, device, tmp_path):
    port, _ = device
    capture = tmp_path / "cap.bin"
    code, out = run(
        capsys,
        "monitor",
        port,
        "--duration",
        "1.2",
        "--capture",
        str(capture),
        "--keepalive",
    )
    assert code == 0
    assert "PING rsp" in out
    assert capture.stat().st_size > 0


def test_no_response(capsys):
    master, port = transport.open_pty()  # nobody answers
    try:
        code = cli.main(["ping", port, "--timeout", "0.1", "--retries", "0"])
    finally:
        os.close(master)
    assert code == 2


def test_matches():
    get = protocol.get(0xEDF0)
    assert transport.matches(get, protocol.decode(":7F0ED009600DB"))
    assert not transport.matches(get, protocol.decode(":A0102000543"))
    assert transport.matches(get, protocol.decode(":4AAAAFD"))
    assert not transport.matches(protocol.ping(), protocol.decode(":11641FD"))
