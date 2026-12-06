"""Device simulator: HEX command handling, text blocks, async messages, faults."""

from pathlib import Path

import pytest

from tools.vedirect_hex import protocol, stream
from tools.vedirect_hex.registers import load_profile
from tools.vedirect_hex.simulator import Faults, Simulator

FIXTURE = Path(__file__).parent / "fixtures" / "test-device.yaml"


@pytest.fixture
def sim():
    s = Simulator(load_profile(FIXTURE))
    s.poll(0)  # consume the first text block
    return s


def hex_frames(data: bytes) -> list[str]:
    return [str(e.frame) if isinstance(e, stream.HexFrame) else repr(e) for e in stream.StreamParser().feed(data)
            if not isinstance(e, stream.TextBlock)]  # fmt: skip


def exchange(sim: Simulator, line: str, now: int = 100) -> list[str]:
    sim.receive(line.encode() + b"\n", now)
    return hex_frames(sim.poll(now))


# Requests and responses quoted from BlueSolar-HEX-protocol.pdf 1.3
@pytest.mark.parametrize(
    ("request_", "response"),
    [
        (":154", ":51641F9"),  # ping: application 1.16
        (":352", ":11641FD"),  # application version
        (":253", ":3020050"),  # unknown command
        (":452", ":4AAAAFD"),  # invalid checksum
        (":7F0ED0071", ":7F0ED009600DB"),  # get battery maximum current: 15.0 A
        (":8F0ED0064000C", ":8F0ED0064000C"),  # set it to 10.0 A
    ],
)
def test_document_examples(sim, request_, response):
    assert exchange(sim, request_) == [response]


def F(command, payload=""):
    return str(protocol.Frame(command, bytes.fromhex(payload)))


@pytest.mark.parametrize(
    ("request_", "response"),
    [
        (F(4), F(1, "53A0")),  # product id 0xA053
        (str(protocol.get(0xFFFF)), F(7, "FFFF01")),  # unknown id
        (F(7, "0001"), F(4, "AAAA")),  # GET without flags byte: frame error
        (F(0, "51FA51FA51FA51FA51FA"), F(4, "0000")),  # bootloader refused
        (F(0xB), F(3, "0B00")),  # reserved command
    ],
)
def test_responses(sim, request_, response):
    assert exchange(sim, request_) == [response]


def test_set_read_only(sim):
    rsp = protocol.decode(exchange(sim, str(protocol.set_(0x0201, b"\x03")))[0])
    assert rsp.flags == protocol.Flags.NOT_SUPPORTED
    assert sim.value("device_state") == 5


def test_set_out_of_range(sim):
    rsp = protocol.decode(
        exchange(sim, str(protocol.set_(0xEDF0, (151).to_bytes(2, "little"))))[0]
    )
    assert rsp.flags == protocol.Flags.PARAMETER_ERROR
    assert sim.value(0xEDF0) == 150


def test_set_accepts_the_extra_value_next_to_a_range():
    # BMV alarm temperature: 0 = disabled or 174..372 K (raw 17400..37200)
    bmv = Simulator(load_profile("bmv-712"))
    bmv.poll(0)
    for raw, flags in (
        (0, None),
        (17400, None),
        (37200, None),
        (100, 4),
        (17399, 4),
        (37201, 4),
    ):
        rsp = protocol.decode(
            exchange(bmv, str(protocol.set_(0x032A, raw.to_bytes(2, "little"))))[0]
        )
        assert rsp.flags == (flags or 0), raw
    assert bmv.value(0x032A) == 37200


def test_set_wrong_size(sim):
    rsp = protocol.decode(exchange(sim, str(protocol.set_(0xEDF0, b"\x01")))[0])
    assert rsp.flags == protocol.Flags.PARAMETER_ERROR


def test_set_unknown_id(sim):
    rsp = protocol.decode(exchange(sim, str(protocol.set_(0x1234, b"\x01")))[0])
    assert rsp.flags == protocol.Flags.UNKNOWN_ID


def test_write_only_register(sim):
    rsp = protocol.decode(exchange(sim, str(protocol.set_(0x1030, b"\x01")))[0])
    assert rsp.flags == protocol.Flags.NONE


def test_string_and_bytes(sim):
    rsp = protocol.decode(exchange(sim, str(protocol.get(0x010A)))[0])
    assert rsp.value == b"HQ1942K7LJ8"
    rsp = protocol.decode(exchange(sim, str(protocol.set_(0x0104, b"\x01\x02\x03")))[0])
    assert rsp.value == b"\x01\x02\x03"


def test_nvm_writes_are_counted(sim):
    for _ in range(3):
        exchange(sim, str(protocol.set_(0x0200, b"\x04")))
    assert sim.nvm_writes[0x0200] == 3


def test_restart_keeps_nvm_and_resets_volatile(sim):
    exchange(sim, str(protocol.set_(0x0200, b"\x04")))
    exchange(sim, str(protocol.set_(0xEDF0, (100).to_bytes(2, "little"))))
    assert exchange(sim, ":64F") == []  # no response
    assert sim.value(0x0200) == 4
    assert sim.value(0xEDF0) == 150


def test_text_block_period(sim):
    assert sim.poll(500) == b""
    assert sim.poll(1000).startswith(b"\r\nPID\t0xA053")
    assert sim.poll(1500) == b""


def test_text_suspended_after_hex(sim):
    exchange(sim, ":154", now=900)
    assert b"PID" not in sim.poll(1000)
    assert b"PID" not in sim.poll(2000)
    assert b"PID" in sim.poll(4000)  # 3000 ms after the last HEX frame


def test_invalid_frame_does_not_suspend_text(sim):
    exchange(sim, ":452", now=900)
    assert b"PID" in sim.poll(1000)


def test_text_always(tmp_path):
    path = tmp_path / "test-device.yaml"
    path.write_text(FIXTURE.read_text().replace("mode: suspend", "mode: always"))
    s = Simulator(load_profile(path))
    s.poll(0)
    s.receive(b":154\n", 900)
    assert b"PID" in s.poll(1000)


def test_async_only_while_hex_active(sim):
    sim.update("device_state", 3, now_ms=100)
    assert sim.poll(100) == b""  # no HEX traffic yet
    exchange(sim, ":154", now=200)
    sim.update("device_state", 4, now_ms=300)
    assert hex_frames(sim.poll(300)) == [
        str(protocol.register_frame(protocol.Command.ASYNC, 0x0201, b"\x04"))
    ]
    sim.update("device_state", 4, now_ms=400)  # unchanged: nothing
    assert hex_frames(sim.poll(400)) == []
    sim.update("device_state", 5, now_ms=200 + 120_000)  # window expired
    assert hex_frames(sim.poll(200 + 120_000)) == []


def test_update_validates(sim):
    with pytest.raises(KeyError):
        sim.update("nope", 1)
    with pytest.raises(Exception, match="out of range"):
        sim.update("device_state", 999)


def test_periodic_async(tmp_path):
    path = tmp_path / "test-device.yaml"
    path.write_text(
        FIXTURE.read_text().replace(
            "async_window_ms: 120000", "async_window_ms: 120000\n  async_ms: 1000"
        )
    )
    s = Simulator(load_profile(path))
    s.receive(b":154\n", 0)
    frames = hex_frames(s.poll(0))
    assert frames[0] == ":51641F9"
    assert {protocol.decode(f).register_id for f in frames[1:]} == {0x0201, 0xEDD5}


def test_split_and_noisy_input(sim):
    for byte in b"garbage\r\n:15":
        sim.receive(bytes([byte]), 100)
    sim.receive(b"4\r\n", 100)
    assert hex_frames(sim.poll(100)) == [":51641F9"]


def test_overlong_frame(sim):
    assert exchange(sim, ":" + "0" * 600) == [":4AAAAFD"]


def test_faults():
    s = Simulator(
        load_profile(FIXTURE),
        Faults(corrupt_every=2, drop_every=3, response_delay_ms=50),
    )
    s.poll(0)
    results = []
    for i in range(3):
        s.receive(b":154\n", 100 * i)
        assert hex_frames(s.poll(100 * i)) == []  # delayed
        results.append(hex_frames(s.poll(100 * i + 50)))
    assert results[0] == [":51641F9"]
    assert "checksum" in results[1][0]  # corrupted
    assert results[2] == []  # dropped
    assert s.stats["corrupted"] == 1 and s.stats["dropped"] == 1


def test_24bit_firmware(tmp_path):
    path = tmp_path / "test-device.yaml"
    path.write_text(
        FIXTURE.read_text().replace("firmware: 0x0116", "firmware: 0x0112FF")
    )
    s = Simulator(load_profile(path))
    s.poll(0)
    assert exchange(s, ":154") == [
        str(protocol.Frame(protocol.Response.PING, b"\xff\x7f"))
    ]
    assert exchange(s, ":352") == [F(3, "0300")]  # App version: unknown command
