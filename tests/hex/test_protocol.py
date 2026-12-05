"""HEX frame codec, checked against the examples of the Victron documents."""

import pytest

from tools.vedirect_hex import protocol
from tools.vedirect_hex.protocol import Command, Flags, Frame, FrameError, Response

# (frame, command, payload) from BlueSolar-HEX-protocol.pdf 1.3 and the VE.Direct FAQ
DOCUMENT_EXAMPLES = [
    (":154", Command.PING, ""),
    (":51641F9", Response.PING, "1641"),
    (":352", Command.APP_VERSION, ""),
    (":11641FD", Response.DONE, "1641"),
    (":451", Command.PRODUCT_ID, ""),
    (":1000351", Response.DONE, "0003"),
    (":64F", Command.RESTART, ""),
    (":7F0ED0071", Command.GET, "F0ED00"),
    (":7F0ED009600DB", Command.GET, "F0ED009600"),
    (":8F0ED0064000C", Command.SET, "F0ED006400"),
    (":253", 0x2, ""),
    (":3020050", Response.UNKNOWN, "0200"),
    (":4AAAAFD", Response.ERROR, "AAAA"),
    (":A0102000543", Command.ASYNC, "01020005"),
    (":70010003E", Command.GET, "001000"),
    (":7001000C80076", Command.GET, "001000C800"),
    (":7FF0F0040", Command.GET, "FF0F00"),
]


@pytest.mark.parametrize(("line", "command", "payload"), DOCUMENT_EXAMPLES)
def test_document_examples_decode(line, command, payload):
    frame = protocol.decode(line)
    assert frame == Frame(command, bytes.fromhex(payload))


@pytest.mark.parametrize(("line", "command", "payload"), DOCUMENT_EXAMPLES)
def test_document_examples_encode(line, command, payload):
    assert Frame(command, bytes.fromhex(payload)).encode() == (line + "\n").encode()


def test_wrong_checksum_from_document_is_rejected():
    # ":452" is the "invalid frame" example of the MPPT document
    with pytest.raises(FrameError, match="checksum"):
        protocol.decode(":452")


@pytest.mark.parametrize(
    "line",
    ["154", ":", ":1", ":15", ":1544", ":15G", ":1 54", ":7F0ED00 71"],
)
def test_malformed_frames(line):
    with pytest.raises(FrameError):
        protocol.decode(line)


def test_decode_accepts_lowercase_and_line_endings():
    assert protocol.decode(b":7f0ed0071\r\n") == protocol.get(0xEDF0)


def test_register_accessors():
    frame = protocol.decode(":7F0ED009600DB")
    assert frame.register_id == 0xEDF0
    assert frame.flags == Flags.NONE
    assert int.from_bytes(frame.value, "little") == 150


def test_register_accessors_need_id_and_flags():
    with pytest.raises(FrameError):
        _ = Frame(Command.GET, b"\x01").register_id


def test_builders():
    assert str(protocol.get(0x0FFF)) == ":7FF0F0040"
    assert str(protocol.set_(0xEDF0, (100).to_bytes(2, "little"))) == ":8F0ED0064000C"
    assert str(protocol.ping()) == ":154"


def test_command_must_be_a_nibble():
    with pytest.raises(FrameError):
        Frame(0x10).encode()


@pytest.mark.parametrize(
    ("word", "text"),
    [
        (0x4116, "application 1.16"),
        (0x0101, "bootloader 1.01"),
        (0xD101, "release candidate D 1.01"),
        (0x7FFF, "application (24-bit version, read 0x0102)"),
    ],
)
def test_describe_version(word, text):
    assert protocol.describe_version(word) == text


def test_encode_version():
    assert protocol.encode_version(0x0116) == 0x4116


@pytest.mark.parametrize(
    ("line", "text"),
    [
        (":3020050", "UNKNOWN command 0x2"),
        (":7F0ED009600DB", "GET rsp reg=0xEDF0 value=9600"),
        (":7F0ED0071", "GET cmd reg=0xEDF0"),
        (":A0102000543", "ASYNC reg=0x0201 value=05"),
        (":4AAAAFD", "ERROR frame error"),
        (":51641F9", "PING rsp application 1.16"),
    ],
)
def test_describe(line, text):
    assert protocol.describe(protocol.decode(line)) == text
