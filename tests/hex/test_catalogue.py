"""The register presets of the component (components/victron/hex_registers.py)."""

import ast
from pathlib import Path

from tools.vedirect_hex import gen_catalogue
from tools.vedirect_hex.registers import FAMILIES, list_profiles, load_profile


def load_presets() -> dict:
    tree = ast.parse(gen_catalogue.CATALOGUE.read_text())
    for node in tree.body:
        if isinstance(node, ast.Assign) and node.targets[0].id == "PRESETS":
            return ast.literal_eval(node.value)
    raise AssertionError("PRESETS not found")


def test_catalogue_is_current(tmp_path: Path):
    out = tmp_path / "hex_registers.py"
    gen_catalogue.generate(out)
    assert out.read_text() == gen_catalogue.CATALOGUE.read_text(), (
        "run: tools/hex-dev.sh gen"
    )


def test_every_profile_has_a_family():
    for name in list_profiles():
        assert load_profile(name).family in FAMILIES, name


def test_presets_cover_all_families():
    presets = load_presets()
    assert set(presets) == set(FAMILIES)
    assert all(presets.values())


def test_preset_fields():
    for family, presets in load_presets().items():
        for name, preset in presets.items():
            where = f"{family}/{name}"
            assert 0 <= preset["register"] <= 0xFFFF, where
            assert preset["type"] in gen_catalogue.COMPONENT_TYPES, where
            assert preset["access"] in ("r", "rw", "w"), where
            assert set(preset) <= {
                "register",
                "type",
                "access",
                "scale",
                "offset",
                "unit",
                "nvm",
                "min",
                "max",
                "options",
            }, where
            for raw, label in preset.get("options", {}).items():
                assert isinstance(raw, int) and isinstance(label, str) and label, where


def test_units_are_home_assistant_units():
    units = {
        p.get("unit") for presets in load_presets().values() for p in presets.values()
    }
    assert not units & (set(gen_catalogue.UNITS) | set(gen_catalogue.CONVERTED_UNITS))


def test_known_presets():
    presets = load_presets()
    assert presets["mppt"]["battery_maximum_current"] == {
        "register": 0xEDF0,
        "type": "un16",
        "access": "rw",
        "scale": 0.1,
        "unit": "A",
        "nvm": True,
    }
    assert presets["mppt"]["device_mode"]["options"] == {1: "On", 4: "Off"}
    assert presets["inverter"]["device_mode"]["options"] == {
        2: "Inverter on",
        4: "Off",
        5: "Eco",
    }
    assert presets["bmv"]["relay_mode"]["options"] == {
        0: "Default",
        1: "Charge",
        2: "Remote",
    }
