"""Component schema tests."""

from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).parent.parent))


class TestSensorDefs:
    def test_sensor_defs_completeness(self):
        from components.victron.sensor import SENSOR_DEFS

        assert len(SENSOR_DEFS) == 54

    def test_first_and_last_sensor(self):
        from components.victron.sensor import (
            CONF_BATTERY_VOLTAGE,
            CONF_DC_INPUT_POWER,
            SENSOR_DEFS,
        )

        keys = list(SENSOR_DEFS)
        assert keys[0] == CONF_BATTERY_VOLTAGE
        assert keys[-1] == CONF_DC_INPUT_POWER

    def test_known_sensors(self):
        from components.victron.sensor import (
            CONF_BATTERY_CURRENT,
            CONF_BATTERY_VOLTAGE,
            CONF_DC_INPUT_POWER,
            CONF_DC_INPUT_VOLTAGE,
            CONF_PANEL_VOLTAGE,
            CONF_STATE_OF_CHARGE,
            CONF_YIELD_TOTAL,
            SENSOR_DEFS,
        )

        assert CONF_BATTERY_VOLTAGE in SENSOR_DEFS
        assert CONF_PANEL_VOLTAGE in SENSOR_DEFS
        assert CONF_BATTERY_CURRENT in SENSOR_DEFS
        assert CONF_YIELD_TOTAL in SENSOR_DEFS
        assert CONF_STATE_OF_CHARGE in SENSOR_DEFS
        assert CONF_DC_INPUT_VOLTAGE in SENSOR_DEFS
        assert CONF_DC_INPUT_POWER in SENSOR_DEFS


class TestTextSensorConstants:
    def test_text_sensor_count(self):
        from components.victron.text_sensor import TEXT_SENSORS

        assert len(TEXT_SENSORS) == 15

    def test_first_and_last_text_sensor(self):
        from components.victron.text_sensor import (
            CONF_CHARGING_MODE,
            CONF_OFF_REASON,
            TEXT_SENSORS,
        )

        assert TEXT_SENSORS[0] == CONF_CHARGING_MODE
        assert TEXT_SENSORS[-1] == CONF_OFF_REASON

    def test_known_text_sensors(self):
        from components.victron.text_sensor import (
            CONF_CHARGING_MODE,
            CONF_ERROR,
            CONF_FIRMWARE_VERSION,
            CONF_OFF_REASON,
            CONF_TRACKING_MODE,
            TEXT_SENSORS,
        )

        assert CONF_CHARGING_MODE in TEXT_SENSORS
        assert CONF_ERROR in TEXT_SENSORS
        assert CONF_TRACKING_MODE in TEXT_SENSORS
        assert CONF_FIRMWARE_VERSION in TEXT_SENSORS
        assert CONF_OFF_REASON in TEXT_SENSORS


class TestBinarySensorDefs:
    def test_binary_sensor_defs_completeness(self):
        from components.victron.binary_sensor import BINARY_SENSOR_DEFS

        assert len(BINARY_SENSOR_DEFS) == 2

    def test_known_binary_sensors(self):
        from components.victron.binary_sensor import (
            BINARY_SENSOR_DEFS,
            CONF_LOAD_STATE,
            CONF_RELAY_STATE,
        )

        assert CONF_LOAD_STATE in BINARY_SENSOR_DEFS
        assert CONF_RELAY_STATE in BINARY_SENSOR_DEFS


class TestHexPresets:
    def test_unique_preset(self):
        from components.victron.hex_schema import find_preset

        family, preset = find_preset("charger_internal_temperature")
        assert family == "mppt"
        assert preset["register"] == 0xEDDB

    def test_family_qualified_preset(self):
        from components.victron.hex_schema import find_preset

        family, preset = find_preset("charger/battery_voltage")
        assert family == "charger"
        assert preset["register"] == 0xED8D

    def test_ambiguous_preset_needs_family(self):
        import esphome.config_validation as cv
        import pytest

        from components.victron.hex_schema import find_preset

        with pytest.raises(cv.Invalid, match="device_family"):
            find_preset("battery_voltage")
        family, preset = find_preset("battery_voltage", "mppt")
        assert (family, preset["register"]) == ("mppt", 0xEDEF)

    def test_unknown_preset(self):
        import esphome.config_validation as cv
        import pytest

        from components.victron.hex_schema import find_preset

        with pytest.raises(cv.Invalid, match="Unknown register preset"):
            find_preset("flux_capacitor")
        with pytest.raises(cv.Invalid, match="Unknown register preset"):
            find_preset("toaster/battery_voltage")

    def test_hub_family_from_raw_config(self):
        from esphome.core import CORE

        from components.victron.hex_schema import hub_family

        CORE.raw_config = {
            "victron": [
                {"id": "mppt", "hex": {"device_family": "mppt"}},
                {"id": "shunt", "hex": {"device_family": "bmv"}},
            ]
        }
        try:
            assert hub_family("mppt") == "mppt"
            assert hub_family("shunt") == "bmv"
            # Two hubs and no victron_id: unknown
            assert hub_family(None) is None
        finally:
            CORE.raw_config = None

    def test_resolve_fills_missing_keys_only(self):
        from components.victron.hex_schema import resolve_preset

        config = resolve_preset(writable=True, unit=True, limits=True)(
            {"preset": "mppt/battery_maximum_current", "max_value": 15}
        )
        assert config["register"] == 0xEDF0
        assert config["type"] == "un16"
        assert config["scale"] == 0.1
        assert config["nvm"] is True
        assert config["unit_of_measurement"] == "A"
        assert config["device_class"] == "current"
        assert config["min_value"] == 0
        assert config["max_value"] == 15
        assert config["step"] == 0.1

    def test_default_number_max_excludes_the_not_available_marker(self):
        from components.victron.hex_schema import resolve_preset

        number = resolve_preset(writable=True, unit=True, limits=True)
        # un16 without documented max: 0xFFFF means "not available"
        assert number({"preset": "mppt/battery_maximum_current"})["max_value"] == 6553.4
        # 0xFFFF is a real value here ("use the maximum")
        config = number({"preset": "mppt/low_temperature_charge_current"})
        assert config["max_value"] == 6553.5

    def test_kelvin_preset_shows_celsius(self):
        from components.victron.hex_schema import resolve_preset

        config = resolve_preset(unit=True)({"preset": "mppt/battery_temperature"})
        assert config["unit_of_measurement"] == "°C"
        assert config["device_class"] == "temperature"
        assert config["scale"] == 0.01
        assert config["offset"] == -273.15

    def test_kelvin_preset_number_limits_in_celsius(self):
        from components.victron.hex_schema import resolve_preset

        config = resolve_preset(writable=True, unit=True, limits=True)(
            {"preset": "bmv/alarm_low_temperature"}
        )
        # Raw 17400..37200 (174..372 K); raw 0 (disabled) is written with victron.set_register
        assert config["min_value"] == -99.15
        assert config["max_value"] == 98.85
        assert config["offset"] == -273.15

    def test_resolve_fills_available_all_and_mask_where_accepted(self):
        from components.victron.hex_schema import resolve_preset

        preset = "mppt/low_temperature_charge_current"
        config = resolve_preset(unit=True, available_all=True)({"preset": preset})
        assert config["available_all"] is True
        # Platforms without the option do not get the key
        assert "available_all" not in resolve_preset(unit=True)({"preset": preset})
        config = resolve_preset(options=True, mask=True)(
            {"preset": "mppt/load_output_control"}
        )
        assert config["mask"] == 0x0F
        assert 4 in config["options"]

    def test_select_mask_must_cover_the_options(self):
        import esphome.config_validation as cv
        import pytest

        from components.victron.hex_schema import validate_mask

        assert validate_mask(
            {"type": "un8", "options": {1: "A", 4: "B"}, "mask": 0x0F}
        )
        with pytest.raises(cv.Invalid, match=r"outside the mask 0xF @"):
            validate_mask({"type": "un8", "options": {1: "A", 0x14: "B"}, "mask": 0x0F})
        # A mask from the preset says how to change it
        with pytest.raises(cv.Invalid, match="of the preset, set `mask`"):
            validate_mask(
                {
                    "preset": "mppt/load_output_control",
                    "type": "un8",
                    "options": {0x84: "Off + timer"},
                    "mask": 0x0F,
                }
            )
        with pytest.raises(cv.Invalid, match="does not fit type un8"):
            validate_mask({"type": "un8", "options": {1: "A"}, "mask": 0x1FF})

    def test_text_sensor_preset_gets_the_mask_of_the_select(self):
        from components.victron.text_sensor import REGISTER_SCHEMA

        config = REGISTER_SCHEMA(
            {"preset": "mppt/load_output_control", "name": "Load output control"}
        )
        assert config["mask"] == 0x0F

    def test_resolve_rejects_writing_read_only(self):
        import esphome.config_validation as cv
        import pytest

        from components.victron.hex_schema import resolve_preset

        with pytest.raises(cv.Invalid, match="read-only"):
            resolve_preset(writable=True)({"preset": "mppt/panel_voltage"})

    def test_write_only_register_is_not_polled(self):
        from components.victron.hex_schema import resolve_preset

        config = resolve_preset(writable=True)({"preset": "inverter/nvm_command"})
        assert config["update_interval"] == "never"

    def test_register_only(self):
        from components.victron.hex_schema import resolve_preset

        config = resolve_preset(register_only=True)({"preset": "mppt/device_mode"})
        assert config == {"preset": "mppt/device_mode", "register": 0x0200}

    def test_energy_is_a_total(self):
        from components.victron.hex_schema import resolve_preset

        config = resolve_preset(unit=True)({"preset": "mppt/yield_today"})
        assert config["device_class"] == "energy"
        assert config["state_class"] == "total_increasing"

    def test_default_accuracy_follows_scale(self):
        from components.victron.hex_schema import default_accuracy

        assert default_accuracy({"scale": 0.01})["accuracy_decimals"] == 2
        assert default_accuracy({"scale": 0.1})["accuracy_decimals"] == 1
        assert default_accuracy({"scale": 0.001})["accuracy_decimals"] == 3
        assert default_accuracy({})["accuracy_decimals"] == 0
        assert default_accuracy({"scale": 10})["accuracy_decimals"] == 0
        assert (
            default_accuracy({"scale": 0.01, "accuracy_decimals": 1})[
                "accuracy_decimals"
            ]
            == 1
        )

    def test_dispatch(self):
        from components.victron.hex_schema import dispatch

        validator = dispatch(lambda c: "hex", lambda c: "text")
        assert validator({"register": 0x0200}) == "hex"
        assert validator({"preset": "device_mode"}) == "hex"
        assert validator({"battery_voltage": {}}) == "text"

    def test_raw_values_must_fit_type(self):
        import esphome.config_validation as cv
        import pytest

        from components.victron.hex_schema import raw_in_type

        assert raw_in_type({"type": "un8", "options": {1: "On"}})
        with pytest.raises(cv.Invalid, match="does not fit"):
            raw_in_type({"type": "un8", "options": {256: "Too big"}})
