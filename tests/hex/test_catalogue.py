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
                "also",
                "available_all",
                "mask",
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
        253: "Hibernate",
    }
    assert presets["bmv"]["relay_mode"]["options"] == {
        0: "Default",
        1: "Charge",
        2: "Remote",
    }


def test_inverter_only_the_nvm_command_writes_flash():
    # Settings stay in RAM until nvm_command (0xEB99) saves them, see the Phoenix Inverter document 2.1
    inverter = load_presets()["inverter"]
    assert [name for name, p in inverter.items() if p.get("nvm")] == ["nvm_command"]


def test_eco_load_detect_is_a_count_of_ac_periods():
    preset = load_presets()["inverter"]["inv_oper_eco_load_detect_periods"]
    assert "scale" not in preset
    assert "unit" not in preset


def test_inverter_device_state_options():
    assert load_presets()["inverter"]["device_state"]["options"] == {
        0: "Off",
        1: "Low power",
        2: "Fault",
        9: "Inverting",
    }


def test_link_device_state_has_the_0x200c_table():
    # BlueSolar and Orion XS HEX documents: 0x200C lists 249 load detect, not 250 blocked
    for family in ("mppt", "orion"):
        options = load_presets()[family]["link_device_state"]["options"]
        assert sorted(options) == [0, 2, 3, 4, 5, 6, 7, 11, 245, 246, 247, 248, 249, 252, 255]


def test_mppt_network_status_is_feedback():
    assert load_presets()["mppt"]["network_status"]["access"] == "r"


def test_bmv_temperature_levels_accept_zero_or_the_documented_range():
    bmv = load_presets()["bmv"]
    names = [
        f"{kind}_{side}_temperature{clear}"
        for kind in ("alarm", "relay")
        for side in ("low", "high")
        for clear in ("", "_clear")
    ]
    for name in names:
        preset = bmv[name]
        assert (preset["min"], preset["max"], preset["also"]) == (17400, 37200, 0), name


def test_low_temperature_charge_current_accepts_the_not_available_marker():
    presets = load_presets()
    assert presets["mppt"]["low_temperature_charge_current"]["available_all"]
    assert presets["orion"]["low_temperature_charge_current"]["available_all"]
    assert not any(
        p.get("available_all")
        for family in presets.values()
        for name, p in family.items()
        if name != "low_temperature_charge_current"
    )


def test_load_output_control_masks_the_reserved_bits():
    preset = load_presets()["mppt"]["load_output_control"]
    assert preset["mask"] == 0x0F
    assert all(raw & ~preset["mask"] == 0 for raw in preset["options"])


def test_tail_current_is_in_ampere_in_both_families():
    # VE.Can register list: "current in 0.1A"; renaming the unit would break HA statistics
    presets = load_presets()
    assert presets["mppt"]["tail_current"]["unit"] == "A"
    assert presets["orion"]["tail_current"]["unit"] == "A"


def test_inverter_device_mode_knows_hibernate():
    # Phoenix Inverter HEX document 2.4.2, firmware 1.15+
    assert load_presets()["inverter"]["device_mode"]["options"][253] == "Hibernate"


def test_charger_device_state_has_the_charger_states():
    # Charger column of the CS table of the VE.Direct protocol
    options = load_presets()["charger"]["device_state"]["options"]
    assert sorted(options) == [0, 2, 3, 4, 5, 6, 11, 246, 247, 248, 255]
    assert options[0] == "Off"
