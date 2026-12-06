"""Register types and the device profiles."""

from pathlib import Path

import pytest

from tools.vedirect_hex import registers
from tools.vedirect_hex.registers import (
    ProfileError,
    decode_value,
    encode_value,
    load_profile,
)

FIXTURE = Path(__file__).parent / "fixtures" / "test-device.yaml"


@pytest.mark.parametrize(
    ("type_", "value", "wire"),
    [
        ("un8", 0xFE, "FE"),
        ("sn8", -2, "FE"),
        ("un16", 150, "9600"),
        ("sn16", -1, "FFFF"),
        ("un24", 0x0112FF, "FF1201"),
        ("un32", 0xFFA05300, "0053A0FF"),
        ("sn32", -2, "FEFFFFFF"),
        ("string", "HQ19", "48513139"),
    ],
)
def test_round_trip(type_, value, wire):
    assert encode_value(type_, value).hex().upper() == wire
    assert decode_value(type_, bytes.fromhex(wire)) == value


@pytest.mark.parametrize(
    ("type_", "value"), [("un8", 256), ("un8", -1), ("sn16", 0x8000), ("un16", "1")]
)
def test_encode_rejects_out_of_range(type_, value):
    with pytest.raises(ProfileError):
        encode_value(type_, value)


def test_decode_rejects_wrong_size():
    with pytest.raises(ProfileError):
        decode_value("un16", b"\x01")


def test_fixture_loads():
    profile = load_profile(FIXTURE)
    reg = profile.register("battery_maximum_current")
    assert reg.physical(reg.value) == 15.0
    assert reg.raw_from_physical(10.0) == 100
    assert profile.register(0xEDEC).physical(-1) == -0.01


@pytest.mark.parametrize(
    ("change", "message"),
    [
        (
            (
                "    - {id: 0x0200, name: device_mode",
                "    - {id: 0x0100, name: device_mode",
            ),
            "duplicate register id",
        ),
        (("name: device_state,", "name: device_mode,"), "duplicate register name"),
        (
            ("type: un8, access: r, value: 5", "type: un8, access: r, value: 300"),
            "out of range",
        ),
        (
            ("type: un8, access: r, value: 5", "type: u9, access: r, value: 5"),
            "unknown type",
        ),
        (("access: r, value: 5", "access: x, value: 5"), "access"),
        (
            (
                "value: 1, nvm: true, min: 0, max: 4",
                "value: 5, nvm: true, min: 0, max: 4",
            ),
            "outside min/max",
        ),
        (("mode: suspend", "mode: sometimes"), "text.mode"),
        (("device: test-device", "device: other"), "does not match"),
        (("product_id: 0xA053\n", ""), "missing 'product_id'"),
    ],
)
def test_invalid_profiles(tmp_path, change, message):
    text = FIXTURE.read_text()
    assert change[0] in text
    path = tmp_path / "test-device.yaml"
    path.write_text(text.replace(change[0], change[1], 1))
    with pytest.raises(ProfileError, match=message):
        load_profile(path)


def test_missing_profile_file():
    with pytest.raises(FileNotFoundError):
        load_profile("does-not-exist")


PROFILES = registers.list_profiles()


def test_profiles_exist():
    assert PROFILES


@pytest.mark.parametrize("name", PROFILES)
def test_profile_is_consistent(name):
    profile = load_profile(name)
    text = dict(field for block in profile.text_blocks for field in block)
    assert int(text["PID"], 16) == profile.product_id
    if 0x0100 in profile.by_id:
        raw = profile.register(0x0100).encode()
        # byte 0 instance, bytes 1+2 product id, byte 3 reserved
        assert int.from_bytes(raw[1:3], "little") == profile.product_id
    for reg in profile.registers:
        if reg.min is not None and reg.max is not None:
            assert reg.min <= reg.max, reg.name


def test_options_must_fit_the_type(tmp_path):
    import yaml

    data = yaml.safe_load(
        (Path(__file__).parent / "fixtures" / "test-device.yaml").read_text()
    )
    data["hex"]["registers"][2]["options"] = {999: "Too big"}
    path = tmp_path / "test-device.yaml"
    path.write_text(yaml.safe_dump(data))
    with pytest.raises(registers.ProfileError, match="invalid option"):
        registers.load_profile(path)


def test_mask_options_must_stay_inside_the_mask(tmp_path):
    import yaml

    data = yaml.safe_load(
        (Path(__file__).parent / "fixtures" / "test-device.yaml").read_text()
    )
    data["hex"]["registers"][2]["options"] = {1: "On", 4: "Off"}
    data["hex"]["registers"][2]["mask"] = 0x03
    path = tmp_path / "test-device.yaml"
    path.write_text(yaml.safe_dump(data))
    with pytest.raises(registers.ProfileError, match="outside the mask"):
        registers.load_profile(path)
    data["hex"]["registers"][2]["mask"] = 0x07
    path.write_text(yaml.safe_dump(data))
    assert registers.load_profile(path).register(0x0200).mask == 0x07


def test_also_extends_the_limits():
    reg = load_profile("bmv-712").register("alarm_low_temperature")
    assert [reg.in_limits(raw) for raw in (0, 100, 17400, 37200, 37201)] == [
        True,
        False,
        True,
        True,
        False,
    ]


def test_unknown_family_is_rejected(tmp_path):
    import yaml

    data = yaml.safe_load(
        (Path(__file__).parent / "fixtures" / "test-device.yaml").read_text()
    )
    data["family"] = "toaster"
    path = tmp_path / "test-device.yaml"
    path.write_text(yaml.safe_dump(data))
    with pytest.raises(registers.ProfileError, match="family"):
        registers.load_profile(path)
