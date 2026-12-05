"""Text block encoder and the mixed Text/HEX stream parser."""

import itertools
from pathlib import Path
import re

import pytest

from tools.vedirect_hex import stream
from tools.vedirect_hex.protocol import Command

TESTS = Path(__file__).resolve().parents[1]
SMARTSOLAR = [
    ("PID", "0xA053"), ("FW", "156"), ("SER#", "HQ1942K7LJ8"), ("V", "12450"), ("I", "0"),
    ("VPV", "10"), ("PPV", "0"), ("CS", "0"), ("MPPT", "0"), ("OR", "0x00000001"),
    ("ERR", "0"), ("LOAD", "ON"), ("IL", "0"), ("H19", "3"), ("H20", "0"), ("H21", "24"),
    ("H22", "1"), ("H23", "15"), ("HSDS", "3"),
]  # fmt: skip


def test_block_checksum_matches_existing_fake_device():
    # tests/fake-smartsolar-mppt.yaml sends the same fields with checksum 0xE1
    fake = (TESTS / "fake-smartsolar-mppt.yaml").read_text()
    assert re.search(r"uart.write: \[0xE1\]", fake)
    assert stream.encode_block(SMARTSOLAR)[-1] == 0xE1


def test_block_sums_to_zero():
    assert sum(stream.encode_block(SMARTSOLAR)) % 256 == 0


def test_parser_reads_block():
    events = list(stream.StreamParser().feed(stream.encode_block(SMARTSOLAR)))
    assert events == [stream.TextBlock(SMARTSOLAR, True)]


def test_parser_detects_corrupted_block():
    data = bytearray(stream.encode_block(SMARTSOLAR))
    data[10] ^= 0x01
    (event,) = stream.StreamParser().feed(bytes(data))
    assert not event.valid


def test_async_frame_inside_text_block():
    # Asynchronous messages may interrupt a text block; the block stays valid
    block = stream.encode_block(SMARTSOLAR)
    cut = block.index(b"VPV")
    data = block[:cut] + b":A0102000543\n" + block[cut:]
    events = list(stream.StreamParser().feed(data))
    assert isinstance(events[0], stream.HexFrame)
    assert events[0].frame.command == Command.ASYNC
    assert events[1] == stream.TextBlock(SMARTSOLAR, True)


def test_checksum_byte_may_be_a_colon():
    printable = [chr(c) for c in range(0x21, 0x7F) if c != ord(":")]
    for value in ("".join(chars) for chars in itertools.product(printable, repeat=3)):
        fields = [("V", value)]
        block = stream.encode_block(fields)
        if block[-1] == ord(":"):
            break
    else:
        pytest.fail("no block with ':' checksum found")
    events = list(stream.StreamParser().feed(block + b":154\n"))
    assert events[0] == stream.TextBlock(fields, True)
    assert isinstance(events[1], stream.HexFrame)


def test_invalid_hex_frame_is_reported():
    (event,) = stream.StreamParser().feed(b":452\n")
    assert isinstance(event, stream.HexError)
    assert "checksum" in event.reason


def test_overlong_hex_frame_is_dropped():
    events = list(stream.StreamParser().feed(b":" + b"0" * 600 + b"\n"))
    assert isinstance(events[0], stream.HexError)


def test_split_feeding():
    parser = stream.StreamParser()
    data = stream.encode_block(SMARTSOLAR) + b":51641F9\n"
    events = [e for byte in data for e in parser.feed(bytes([byte]))]
    assert len(events) == 2
