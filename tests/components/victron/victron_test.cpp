#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "common.h"
#include "smartsolar_mppt.h"
#include "smartsolar_mppt_150_70_rev2.h"
#include "bmv.h"
#include "bmv712.h"
#include "bluesmart_ip22.h"
#include "bluesmart_ip65.h"
#include "phoenix_inverter.h"
#include "multi_rs_solar.h"
#include "orion_xs.h"

namespace esphome::victron::testing {

// ── SmartSolar MPPT 75|15 ─────────────────────────────────────────────────────

// A line without separators (wrong level, inverted signal) must not grow the
// field buffers without limit, and the next valid block is still decoded.
TEST(VictronTextParserTest, GarbageWithoutSeparatorsIsBounded) {
  TestableVictron v;
  sensor::Sensor bat_v;
  v.set_battery_voltage_sensor(&bat_v);
  feed(v, std::vector<uint8_t>(5000, 'A'));
  EXPECT_LE(v.label_.size(), 64u);
  feed(v, std::vector<uint8_t>{'\r', '\n', 'V', '\t'});
  feed(v, std::vector<uint8_t>(5000, '1'));
  EXPECT_LE(v.value_.size(), 64u);
  expire_rx_timeout(v);
  process_frame(v, SMARTSOLAR_MPPT_FRAME);
  EXPECT_NEAR(bat_v.state, 12.45f, 0.001f);
}

TEST(VictronSmartSolarMpptTest, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, bat_i, panel_v, panel_p, load_i;
  binary_sensor::BinarySensor load;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_panel_voltage_sensor(&panel_v);
  v.set_panel_power_sensor(&panel_p);
  v.set_load_current_sensor(&load_i);
  v.set_load_state_binary_sensor(&load);

  process_frame(v, SMARTSOLAR_MPPT_FRAME);

  EXPECT_NEAR(bat_v.state, 12.45f, 0.001f);
  EXPECT_NEAR(bat_i.state, 0.0f, 0.001f);
  EXPECT_NEAR(panel_v.state, 0.01f, 0.001f);
  EXPECT_FLOAT_EQ(panel_p.state, 0.0f);
  EXPECT_NEAR(load_i.state, 0.0f, 0.001f);
  EXPECT_TRUE(load.state);
}

TEST(VictronSmartSolarMpptTest, ChargingMode) {
  TestableVictron v;
  sensor::Sensor cs_id, mppt_id;
  text_sensor::TextSensor cs_text, mppt_text;
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);
  v.set_tracking_mode_id_sensor(&mppt_id);
  v.set_tracking_mode_text_sensor(&mppt_text);

  process_frame(v, SMARTSOLAR_MPPT_FRAME);

  EXPECT_FLOAT_EQ(cs_id.state, 0.0f);
  EXPECT_EQ(cs_text.state, "Off");
  EXPECT_FLOAT_EQ(mppt_id.state, 0.0f);
  EXPECT_EQ(mppt_text.state, "Off");
}

TEST(VictronSmartSolarMpptTest, OffReason) {
  TestableVictron v;
  sensor::Sensor bitmask;
  text_sensor::TextSensor reason;
  v.set_off_reason_bitmask_sensor(&bitmask);
  v.set_off_reason_text_sensor(&reason);

  process_frame(v, SMARTSOLAR_MPPT_FRAME);

  EXPECT_FLOAT_EQ(bitmask.state, 1.0f);
  EXPECT_EQ(reason.state, "No input power");
}

TEST(VictronSmartSolarMpptTest, ErrorCode) {
  TestableVictron v;
  sensor::Sensor err_id;
  text_sensor::TextSensor err_text;
  v.set_error_code_sensor(&err_id);
  v.set_error_text_sensor(&err_text);

  process_frame(v, SMARTSOLAR_MPPT_FRAME);

  EXPECT_FLOAT_EQ(err_id.state, 0.0f);
  EXPECT_EQ(err_text.state, "No error");
}

TEST(VictronSmartSolarMpptTest, YieldHistory) {
  TestableVictron v;
  sensor::Sensor h19, h20, h21, h22, h23, hsds;
  v.set_yield_total_sensor(&h19);
  v.set_yield_today_sensor(&h20);
  v.set_max_power_today_sensor(&h21);
  v.set_yield_yesterday_sensor(&h22);
  v.set_max_power_yesterday_sensor(&h23);
  v.set_day_number_sensor(&hsds);

  process_frame(v, SMARTSOLAR_MPPT_FRAME);

  EXPECT_NEAR(h19.state, 30.0f, 0.1f);
  EXPECT_NEAR(h20.state, 0.0f, 0.1f);
  EXPECT_FLOAT_EQ(h21.state, 24.0f);
  EXPECT_NEAR(h22.state, 10.0f, 0.1f);
  EXPECT_FLOAT_EQ(h23.state, 15.0f);
  EXPECT_FLOAT_EQ(hsds.state, 3.0f);
}

TEST(VictronSmartSolarMpptTest, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fw, serial;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_text_sensor(&fw);
  v.set_serial_number_text_sensor(&serial);

  process_frame(v, SMARTSOLAR_MPPT_FRAME);

  EXPECT_EQ(device_type.state, "SmartSolar MPPT 75|15");
  EXPECT_EQ(fw.state, "1.56");
  EXPECT_EQ(serial.state, "HQ1942K7LJ8");
}

// ── SmartSolar MPPT 150|70 rev2 ───────────────────────────────────────────────

TEST(VictronSmartSolarMppt15070Rev2Test, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, bat_i, panel_v, panel_p;
  binary_sensor::BinarySensor load, relay;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_panel_voltage_sensor(&panel_v);
  v.set_panel_power_sensor(&panel_p);
  v.set_load_state_binary_sensor(&load);
  v.set_relay_state_binary_sensor(&relay);

  process_frame(v, SMARTSOLAR_MPPT_150_70_REV2_FRAME);

  EXPECT_NEAR(bat_v.state, 52.70f, 0.001f);
  EXPECT_NEAR(bat_i.state, 7.60f, 0.001f);
  EXPECT_NEAR(panel_v.state, 103.87f, 0.01f);
  EXPECT_FLOAT_EQ(panel_p.state, 412.0f);
  EXPECT_TRUE(load.state);
  EXPECT_FALSE(relay.state);
}

TEST(VictronSmartSolarMppt15070Rev2Test, ChargingMode) {
  TestableVictron v;
  sensor::Sensor cs_id, mppt_id;
  text_sensor::TextSensor cs_text, mppt_text;
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);
  v.set_tracking_mode_id_sensor(&mppt_id);
  v.set_tracking_mode_text_sensor(&mppt_text);

  process_frame(v, SMARTSOLAR_MPPT_150_70_REV2_FRAME);

  EXPECT_FLOAT_EQ(cs_id.state, 3.0f);
  EXPECT_EQ(cs_text.state, "Bulk");
  EXPECT_FLOAT_EQ(mppt_id.state, 2.0f);
  EXPECT_EQ(mppt_text.state, "Active");
}

TEST(VictronSmartSolarMppt15070Rev2Test, OffReasonZero) {
  TestableVictron v;
  sensor::Sensor bitmask;
  text_sensor::TextSensor reason;
  v.set_off_reason_bitmask_sensor(&bitmask);
  v.set_off_reason_text_sensor(&reason);

  process_frame(v, SMARTSOLAR_MPPT_150_70_REV2_FRAME);

  EXPECT_FLOAT_EQ(bitmask.state, 0.0f);
  EXPECT_EQ(reason.state, "");
}

TEST(VictronSmartSolarMppt15070Rev2Test, YieldHistory) {
  TestableVictron v;
  sensor::Sensor h19, h20, h21, h22, h23, hsds;
  v.set_yield_total_sensor(&h19);
  v.set_yield_today_sensor(&h20);
  v.set_max_power_today_sensor(&h21);
  v.set_yield_yesterday_sensor(&h22);
  v.set_max_power_yesterday_sensor(&h23);
  v.set_day_number_sensor(&hsds);

  process_frame(v, SMARTSOLAR_MPPT_150_70_REV2_FRAME);

  EXPECT_NEAR(h19.state, 11580.0f, 1.0f);
  EXPECT_NEAR(h20.state, 770.0f, 1.0f);
  EXPECT_FLOAT_EQ(h21.state, 479.0f);
  EXPECT_NEAR(h22.state, 1350.0f, 1.0f);
  EXPECT_FLOAT_EQ(h23.state, 525.0f);
  EXPECT_FLOAT_EQ(hsds.state, 2.0f);
}

TEST(VictronSmartSolarMppt15070Rev2Test, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fwe, serial;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_24bit_text_sensor(&fwe);
  v.set_serial_number_text_sensor(&serial);

  process_frame(v, SMARTSOLAR_MPPT_150_70_REV2_FRAME);

  EXPECT_EQ(device_type.state, "SmartSolar MPPT 150|70 rev2");
  EXPECT_EQ(fwe.state, "3.16-official");
  EXPECT_EQ(serial.state, "HQ2247EP3FN");
}

// ── BMV-702 ───────────────────────────────────────────────────────────────────

TEST(VictronBmvTest, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, aux_v, mid_v, mid_dev, bat_i, bat_t, pow, ce, soc, ttg;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_auxiliary_battery_voltage_sensor(&aux_v);
  v.set_midpoint_voltage_of_the_battery_bank_sensor(&mid_v);
  v.set_midpoint_deviation_of_the_battery_bank_sensor(&mid_dev);
  v.set_battery_current_sensor(&bat_i);
  v.set_battery_temperature_sensor(&bat_t);
  v.set_instantaneous_power_sensor(&pow);
  v.set_consumed_amp_hours_sensor(&ce);
  v.set_state_of_charge_sensor(&soc);
  v.set_time_to_go_sensor(&ttg);

  process_frame(v, BMV_FRAME);

  EXPECT_NEAR(bat_v.state, 12.80f, 0.001f);
  EXPECT_NEAR(aux_v.state, 12.80f, 0.001f);
  EXPECT_NEAR(mid_v.state, 1.28f, 0.001f);
  EXPECT_NEAR(mid_dev.state, 12.0f, 0.01f);
  EXPECT_NEAR(bat_i.state, 15.0f, 0.001f);
  EXPECT_FLOAT_EQ(bat_t.state, 25.0f);
  EXPECT_FLOAT_EQ(pow.state, 130.0f);
  EXPECT_NEAR(ce.state, 13.5f, 0.001f);
  EXPECT_NEAR(soc.state, 87.6f, 0.01f);
  EXPECT_FLOAT_EQ(ttg.state, 45.0f);
}

TEST(VictronBmvTest, AlarmAndRelay) {
  TestableVictron v;
  text_sensor::TextSensor alarm, ar;
  binary_sensor::BinarySensor relay;
  v.set_alarm_condition_active_text_sensor(&alarm);
  v.set_alarm_reason_text_sensor(&ar);
  v.set_relay_state_binary_sensor(&relay);

  process_frame(v, BMV_FRAME);

  EXPECT_EQ(alarm.state, "OFF");
  EXPECT_FALSE(relay.state);
  EXPECT_EQ(ar.state, "Low Voltage");
}

TEST(VictronBmvTest, HistoryCounters) {
  TestableVictron v;
  sensor::Sensor h1, h2, h3, h4, h5, h6, h7, h8, h9, h10, h11, h12, h15, h16, h17, h18;
  v.set_depth_of_the_deepest_discharge_sensor(&h1);
  v.set_depth_of_the_last_discharge_sensor(&h2);
  v.set_depth_of_the_average_discharge_sensor(&h3);
  v.set_number_of_charge_cycles_sensor(&h4);
  v.set_number_of_full_discharges_sensor(&h5);
  v.set_cumulative_amp_hours_drawn_sensor(&h6);
  v.set_min_battery_voltage_sensor(&h7);
  v.set_max_battery_voltage_sensor(&h8);
  v.set_last_full_charge_sensor(&h9);
  v.set_number_of_automatic_synchronizations_sensor(&h10);
  v.set_number_of_low_main_voltage_alarms_sensor(&h11);
  v.set_number_of_high_main_voltage_alarms_sensor(&h12);
  v.set_min_auxiliary_battery_voltage_sensor(&h15);
  v.set_max_auxiliary_battery_voltage_sensor(&h16);
  v.set_amount_of_discharged_energy_sensor(&h17);
  v.set_amount_of_charged_energy_sensor(&h18);

  process_frame(v, BMV_FRAME);

  EXPECT_NEAR(h1.state, 55.0f, 0.001f);
  EXPECT_NEAR(h2.state, 15.0f, 0.001f);
  EXPECT_NEAR(h3.state, 13.0f, 0.001f);
  EXPECT_FLOAT_EQ(h4.state, 230.0f);
  EXPECT_FLOAT_EQ(h5.state, 12.0f);
  EXPECT_NEAR(h6.state, 234.0f, 0.001f);
  EXPECT_NEAR(h7.state, 11.0f, 0.001f);
  EXPECT_NEAR(h8.state, 14.8f, 0.001f);
  EXPECT_NEAR(h9.state, 120.0f, 0.1f);
  EXPECT_FLOAT_EQ(h10.state, 45.0f);
  EXPECT_FLOAT_EQ(h11.state, 5.0f);
  EXPECT_FLOAT_EQ(h12.state, 0.0f);
  EXPECT_NEAR(h15.state, 11.5f, 0.001f);
  EXPECT_NEAR(h16.state, 14.8f, 0.001f);
  EXPECT_NEAR(h17.state, 340.0f, 0.1f);
  EXPECT_NEAR(h18.state, 450.0f, 0.1f);
}

TEST(VictronBmvTest, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, model;
  v.set_device_type_text_sensor(&device_type);
  v.set_model_description_text_sensor(&model);

  process_frame(v, BMV_FRAME);

  EXPECT_EQ(device_type.state, "BMV-702");
  EXPECT_EQ(model.state, "702");
}

TEST(VictronBmvTest, DcMonitorMode) {
  TestableVictron v;
  sensor::Sensor mon_id;
  text_sensor::TextSensor mon_text;
  v.set_dc_monitor_mode_id_sensor(&mon_id);
  v.set_dc_monitor_mode_text_sensor(&mon_text);

  process_frame(v, BMV_WITH_DC_MONITOR_FRAME);

  EXPECT_FLOAT_EQ(mon_id.state, -1.0f);
  EXPECT_EQ(mon_text.state, "Generic source");
}

// ── BMV-712 Smart ─────────────────────────────────────────────────────────────

TEST(VictronBmv712Test, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, aux_v, bat_i, pow, ce, soc, ttg;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_auxiliary_battery_voltage_sensor(&aux_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_instantaneous_power_sensor(&pow);
  v.set_consumed_amp_hours_sensor(&ce);
  v.set_state_of_charge_sensor(&soc);
  v.set_time_to_go_sensor(&ttg);

  process_frame(v, BMV712_FRAME);

  EXPECT_NEAR(bat_v.state, 26.464f, 0.001f);
  EXPECT_NEAR(aux_v.state, 0.034f, 0.001f);
  EXPECT_NEAR(bat_i.state, -5.647f, 0.001f);
  EXPECT_FLOAT_EQ(pow.state, -149.0f);
  EXPECT_NEAR(ce.state, -6.671f, 0.001f);
  EXPECT_NEAR(soc.state, 93.7f, 0.01f);
  EXPECT_FLOAT_EQ(ttg.state, 436.0f);
}

TEST(VictronBmv712Test, AlarmAndRelay) {
  TestableVictron v;
  text_sensor::TextSensor alarm, ar;
  binary_sensor::BinarySensor relay;
  v.set_alarm_condition_active_text_sensor(&alarm);
  v.set_alarm_reason_text_sensor(&ar);
  v.set_relay_state_binary_sensor(&relay);

  process_frame(v, BMV712_FRAME);

  EXPECT_EQ(alarm.state, "OFF");
  EXPECT_FALSE(relay.state);
  EXPECT_EQ(ar.state, "No alarm");
}

TEST(VictronBmv712Test, DcMonitorMode) {
  TestableVictron v;
  sensor::Sensor mon_id;
  text_sensor::TextSensor mon_text;
  v.set_dc_monitor_mode_id_sensor(&mon_id);
  v.set_dc_monitor_mode_text_sensor(&mon_text);

  process_frame(v, BMV712_FRAME);

  EXPECT_FLOAT_EQ(mon_id.state, 0.0f);
  EXPECT_EQ(mon_text.state, "Battery monitor (BMV)");
}

TEST(VictronBmv712Test, HistoryCounters) {
  TestableVictron v;
  sensor::Sensor h1, h2, h3, h4, h5, h6, h7, h8, h9, h10, h11, h12, h15, h16, h17, h18;
  v.set_depth_of_the_deepest_discharge_sensor(&h1);
  v.set_depth_of_the_last_discharge_sensor(&h2);
  v.set_depth_of_the_average_discharge_sensor(&h3);
  v.set_number_of_charge_cycles_sensor(&h4);
  v.set_number_of_full_discharges_sensor(&h5);
  v.set_cumulative_amp_hours_drawn_sensor(&h6);
  v.set_min_battery_voltage_sensor(&h7);
  v.set_max_battery_voltage_sensor(&h8);
  v.set_last_full_charge_sensor(&h9);
  v.set_number_of_automatic_synchronizations_sensor(&h10);
  v.set_number_of_low_main_voltage_alarms_sensor(&h11);
  v.set_number_of_high_main_voltage_alarms_sensor(&h12);
  v.set_min_auxiliary_battery_voltage_sensor(&h15);
  v.set_max_auxiliary_battery_voltage_sensor(&h16);
  v.set_amount_of_discharged_energy_sensor(&h17);
  v.set_amount_of_charged_energy_sensor(&h18);

  process_frame(v, BMV712_FRAME);

  EXPECT_NEAR(h1.state, -96.47f, 0.01f);
  EXPECT_NEAR(h2.state, -6.671f, 0.001f);
  EXPECT_NEAR(h3.state, -26.485f, 0.001f);
  EXPECT_FLOAT_EQ(h4.state, 29.0f);
  EXPECT_FLOAT_EQ(h5.state, 4.0f);
  EXPECT_NEAR(h6.state, -2316.635f, 0.001f);
  EXPECT_NEAR(h7.state, 0.027f, 0.001f);
  EXPECT_NEAR(h8.state, 28.776f, 0.001f);
  EXPECT_NEAR(h9.state, 118.9f, 0.1f);
  EXPECT_FLOAT_EQ(h10.state, 31.0f);
  EXPECT_FLOAT_EQ(h11.state, 0.0f);
  EXPECT_FLOAT_EQ(h12.state, 0.0f);
  EXPECT_NEAR(h15.state, 0.022f, 0.001f);
  EXPECT_NEAR(h16.state, 0.038f, 0.001f);
  EXPECT_NEAR(h17.state, 60660.0f, 1.0f);
  EXPECT_NEAR(h18.state, 61170.0f, 1.0f);
}

TEST(VictronBmv712Test, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fw, model;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_text_sensor(&fw);
  v.set_model_description_text_sensor(&model);

  process_frame(v, BMV712_FRAME);

  EXPECT_EQ(device_type.state, "BMV-712 Smart");
  EXPECT_EQ(fw.state, "4.08");
  EXPECT_EQ(model.state, "712 Smart");
}

// ── Blue Smart IP22 Charger 24|8 ─────────────────────────────────────────────

TEST(VictronBlueSmartIp22Test, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, bat_i, bat_t, err_id;
  text_sensor::TextSensor err_text, cs_text;
  sensor::Sensor cs_id;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_battery_temperature_sensor(&bat_t);
  v.set_error_code_sensor(&err_id);
  v.set_error_text_sensor(&err_text);
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);

  process_frame(v, BLUESMART_IP22_FRAME);

  EXPECT_NEAR(bat_v.state, 26.87f, 0.001f);
  EXPECT_NEAR(bat_i.state, 2.0f, 0.001f);
  EXPECT_TRUE(std::isnan(bat_t.state));
  EXPECT_FLOAT_EQ(err_id.state, 0.0f);
  EXPECT_EQ(err_text.state, "No error");
  EXPECT_FLOAT_EQ(cs_id.state, 3.0f);
  EXPECT_EQ(cs_text.state, "Bulk");
}

TEST(VictronBlueSmartIp22Test, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fwe, serial, hwrev;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_24bit_text_sensor(&fwe);
  v.set_serial_number_text_sensor(&serial);
  v.set_hardware_revision_text_sensor(&hwrev);

  process_frame(v, BLUESMART_IP22_FRAME);

  EXPECT_EQ(device_type.state, "Blue Smart IP22 Charger 24|8");
  EXPECT_EQ(fwe.state, "3.42-official");
  EXPECT_EQ(serial.state, "HQ2249TNFVM");
  EXPECT_EQ(hwrev.state, "57825");
}

// ── Blue Smart IP65 Charger 12|25 ────────────────────────────────────────────

TEST(VictronBlueSmartIp65Test, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, bat_i, err_id, cs_id;
  text_sensor::TextSensor err_text, cs_text;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_error_code_sensor(&err_id);
  v.set_error_text_sensor(&err_text);
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);

  process_frame(v, BLUESMART_IP65_FRAME);

  EXPECT_NEAR(bat_v.state, 14.2f, 0.001f);
  EXPECT_NEAR(bat_i.state, 1.0f, 0.001f);
  EXPECT_FLOAT_EQ(err_id.state, 0.0f);
  EXPECT_EQ(err_text.state, "No error");
  EXPECT_FLOAT_EQ(cs_id.state, 4.0f);
  EXPECT_EQ(cs_text.state, "Absorption");
}

TEST(VictronBlueSmartIp65Test, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fwe, serial, hwrev;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_24bit_text_sensor(&fwe);
  v.set_serial_number_text_sensor(&serial);
  v.set_hardware_revision_text_sensor(&hwrev);

  process_frame(v, BLUESMART_IP65_FRAME);

  EXPECT_EQ(device_type.state, "Blue Smart IP65 Charger 12|25");
  EXPECT_EQ(fwe.state, "3.25-official");
  EXPECT_EQ(serial.state, "HQ2232GGMEH");
  EXPECT_EQ(hwrev.state, "136663");
}

// ── Phoenix Inverter 12V 250VA 230V ──────────────────────────────────────────

TEST(VictronPhoenixInverterTest, AcOutputAndMode) {
  TestableVictron v;
  sensor::Sensor ac_v, ac_i, cs_id, mode_id, warn_id;
  text_sensor::TextSensor cs_text, mode_text, warn_text, ar;
  v.set_ac_out_voltage_sensor(&ac_v);
  v.set_ac_out_current_sensor(&ac_i);
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);
  v.set_device_mode_id_sensor(&mode_id);
  v.set_device_mode_text_sensor(&mode_text);
  v.set_warning_code_sensor(&warn_id);
  v.set_warning_text_sensor(&warn_text);
  v.set_alarm_reason_text_sensor(&ar);

  process_frame(v, PHOENIX_INVERTER_FRAME);

  EXPECT_NEAR(ac_v.state, 230.0f, 0.01f);
  EXPECT_NEAR(ac_i.state, 5.0f, 0.01f);
  EXPECT_FLOAT_EQ(cs_id.state, 5.0f);
  EXPECT_EQ(cs_text.state, "Float");
  EXPECT_FLOAT_EQ(mode_id.state, 2.0f);
  EXPECT_EQ(mode_text.state, "On");
  EXPECT_FLOAT_EQ(warn_id.state, 1.0f);
  EXPECT_EQ(warn_text.state, "Low Voltage");
  EXPECT_EQ(ar.state, "Low Voltage");
}

TEST(VictronPhoenixInverterTest, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, serial;
  v.set_device_type_text_sensor(&device_type);
  v.set_serial_number_text_sensor(&serial);

  process_frame(v, PHOENIX_INVERTER_FRAME);

  EXPECT_EQ(device_type.state, "Phoenix Inverter 12V 250VA 230V");
  EXPECT_EQ(serial.state, "HQ141112345");
}

// ── Multi RS Solar 48V 6000VA 230V ───────────────────────────────────────────

TEST(VictronMultiRsSolarTest, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, bat_i, panel_v, panel_p, ac_v, ac_i;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_panel_voltage_sensor(&panel_v);
  v.set_panel_power_sensor(&panel_p);
  v.set_ac_out_voltage_sensor(&ac_v);
  v.set_ac_out_current_sensor(&ac_i);

  process_frame(v, MULTI_RS_SOLAR_FRAME);

  EXPECT_NEAR(bat_v.state, 56.65f, 0.001f);
  EXPECT_NEAR(bat_i.state, -3.2f, 0.001f);
  EXPECT_NEAR(panel_v.state, 190.09f, 0.01f);
  EXPECT_FLOAT_EQ(panel_p.state, 0.0f);
  EXPECT_NEAR(ac_v.state, 230.01f, 0.01f);
  EXPECT_NEAR(ac_i.state, 1.0f, 0.01f);
}

TEST(VictronMultiRsSolarTest, ChargingModeAndError) {
  TestableVictron v;
  sensor::Sensor cs_id, err_id;
  text_sensor::TextSensor cs_text, err_text;
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);
  v.set_error_code_sensor(&err_id);
  v.set_error_text_sensor(&err_text);

  process_frame(v, MULTI_RS_SOLAR_FRAME);

  EXPECT_FLOAT_EQ(cs_id.state, 6.0f);
  EXPECT_EQ(cs_text.state, "Storage");
  EXPECT_FLOAT_EQ(err_id.state, 0.0f);
  EXPECT_EQ(err_text.state, "No error");
}

TEST(VictronMultiRsSolarTest, YieldHistory) {
  TestableVictron v;
  sensor::Sensor h19, h20, h21, h22, h23, hsds;
  v.set_yield_total_sensor(&h19);
  v.set_yield_today_sensor(&h20);
  v.set_max_power_today_sensor(&h21);
  v.set_yield_yesterday_sensor(&h22);
  v.set_max_power_yesterday_sensor(&h23);
  v.set_day_number_sensor(&hsds);

  process_frame(v, MULTI_RS_SOLAR_FRAME);

  EXPECT_NEAR(h19.state, 25510.0f, 1.0f);
  EXPECT_NEAR(h20.state, 2170.0f, 1.0f);
  EXPECT_FLOAT_EQ(h21.state, 1289.0f);
  EXPECT_NEAR(h22.state, 2640.0f, 1.0f);
  EXPECT_FLOAT_EQ(h23.state, 1404.0f);
  EXPECT_FLOAT_EQ(hsds.state, 5.0f);
}

TEST(VictronMultiRsSolarTest, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fwe, serial;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_24bit_text_sensor(&fwe);
  v.set_serial_number_text_sensor(&serial);

  process_frame(v, MULTI_RS_SOLAR_FRAME);

  EXPECT_EQ(device_type.state, "Multi RS Solar 48V 6000VA 230V");
  EXPECT_EQ(fwe.state, "1.09-official");
  EXPECT_EQ(serial.state, "HQ2206WVU9D");
}

// ── Orion XS 12V/12V-50A ─────────────────────────────────────────────────────

TEST(VictronOrionXsTest, VoltagesAndCurrents) {
  TestableVictron v;
  sensor::Sensor bat_v, bat_i, pow, dc_in_v, dc_in_i, dc_in_p;
  v.set_battery_voltage_sensor(&bat_v);
  v.set_battery_current_sensor(&bat_i);
  v.set_instantaneous_power_sensor(&pow);
  v.set_dc_input_voltage_sensor(&dc_in_v);
  v.set_dc_input_current_sensor(&dc_in_i);
  v.set_dc_input_power_sensor(&dc_in_p);

  process_frame(v, ORION_XS_FRAME);

  EXPECT_NEAR(bat_v.state, 13.22f, 0.001f);
  EXPECT_NEAR(bat_i.state, 0.0f, 0.001f);
  EXPECT_FLOAT_EQ(pow.state, 0.0f);
  EXPECT_NEAR(dc_in_v.state, 12.62f, 0.01f);
  EXPECT_NEAR(dc_in_i.state, 0.0f, 0.001f);
  EXPECT_FLOAT_EQ(dc_in_p.state, 0.0f);
}

TEST(VictronOrionXsTest, ChargingModeAndError) {
  TestableVictron v;
  sensor::Sensor cs_id, err_id;
  text_sensor::TextSensor cs_text, err_text;
  v.set_charging_mode_id_sensor(&cs_id);
  v.set_charging_mode_text_sensor(&cs_text);
  v.set_error_code_sensor(&err_id);
  v.set_error_text_sensor(&err_text);

  process_frame(v, ORION_XS_FRAME);

  EXPECT_FLOAT_EQ(cs_id.state, 0.0f);
  EXPECT_EQ(cs_text.state, "Off");
  EXPECT_FLOAT_EQ(err_id.state, 0.0f);
  EXPECT_EQ(err_text.state, "No error");
}

TEST(VictronOrionXsTest, OffReasonMultipleBits) {
  TestableVictron v;
  sensor::Sensor bitmask;
  text_sensor::TextSensor reason;
  v.set_off_reason_bitmask_sensor(&bitmask);
  v.set_off_reason_text_sensor(&reason);

  process_frame(v, ORION_XS_FRAME);

  EXPECT_FLOAT_EQ(bitmask.state, 9.0f);
  EXPECT_EQ(reason.state, "No input power;Remote input");
}

TEST(VictronOrionXsTest, DeviceInfo) {
  TestableVictron v;
  text_sensor::TextSensor device_type, fwe, serial;
  v.set_device_type_text_sensor(&device_type);
  v.set_firmware_version_24bit_text_sensor(&fwe);
  v.set_serial_number_text_sensor(&serial);

  process_frame(v, ORION_XS_FRAME);

  EXPECT_EQ(device_type.state, "Orion XS 12V/12V-50A");
  EXPECT_EQ(fwe.state, "1.12-official");
  EXPECT_EQ(serial.state, "HQ2433EWGZZ");
}

// ── Edge cases ────────────────────────────────────────────────────────────────

TEST(VictronEdgeCaseTest, TemperatureNotAvailable) {
  TestableVictron v;
  sensor::Sensor bat_t;
  v.set_battery_temperature_sensor(&bat_t);

  decode(v, "T", "---");

  EXPECT_TRUE(std::isnan(bat_t.state));
}

TEST(VictronEdgeCaseTest, FirmwareVersionOncePublished) {
  TestableVictron v;
  text_sensor::TextSensor fw;
  v.set_firmware_version_text_sensor(&fw);

  decode(v, "FW", "156");
  EXPECT_EQ(fw.state, "1.56");

  decode(v, "FW", "157");
  EXPECT_EQ(fw.state, "1.56");
}

TEST(VictronEdgeCaseTest, AcOutCurrentNegativeClampedToZero) {
  TestableVictron v;
  sensor::Sensor ac_i;
  v.set_ac_out_current_sensor(&ac_i);

  decode(v, "AC_OUT_I", "-50");

  EXPECT_FLOAT_EQ(ac_i.state, 0.0f);
}

TEST(VictronEdgeCaseTest, NullSensorsDoNotCrash) {
  TestableVictron v;
  process_frame(v, SMARTSOLAR_MPPT_FRAME);
  process_frame(v, SMARTSOLAR_MPPT_150_70_REV2_FRAME);
  process_frame(v, BMV_FRAME);
  process_frame(v, BMV712_FRAME);
  process_frame(v, BLUESMART_IP22_FRAME);
  process_frame(v, BLUESMART_IP65_FRAME);
  process_frame(v, PHOENIX_INVERTER_FRAME);
  process_frame(v, MULTI_RS_SOLAR_FRAME);
  process_frame(v, ORION_XS_FRAME);
}

TEST(VictronEdgeCaseTest, H6NotAvailable) {
  TestableVictron v;
  sensor::Sensor h6;
  v.set_cumulative_amp_hours_drawn_sensor(&h6);
  decode(v, "H6", "---");
  EXPECT_TRUE(std::isnan(h6.state));
}

TEST(VictronEdgeCaseTest, H9NotAvailable) {
  TestableVictron v;
  sensor::Sensor h9;
  v.set_last_full_charge_sensor(&h9);
  decode(v, "H9", "---");
  EXPECT_TRUE(std::isnan(h9.state));
}

TEST(VictronEdgeCaseTest, H10NotAvailable) {
  TestableVictron v;
  sensor::Sensor h10;
  v.set_number_of_automatic_synchronizations_sensor(&h10);
  decode(v, "H10", "---");
  EXPECT_TRUE(std::isnan(h10.state));
}

TEST(VictronEdgeCaseTest, LoadStateOff) {
  TestableVictron v;
  binary_sensor::BinarySensor load;
  v.set_load_state_binary_sensor(&load);
  decode(v, "LOAD", "OFF");
  EXPECT_FALSE(load.state);
}

TEST(VictronEdgeCaseTest, LoadStateLowercaseOn) {
  TestableVictron v;
  binary_sensor::BinarySensor load;
  v.set_load_state_binary_sensor(&load);
  decode(v, "LOAD", "On");
  EXPECT_TRUE(load.state);
}

TEST(VictronEdgeCaseTest, RelayStateOn) {
  TestableVictron v;
  binary_sensor::BinarySensor relay;
  v.set_relay_state_binary_sensor(&relay);
  decode(v, "Relay", "On");
  EXPECT_TRUE(relay.state);
}

TEST(VictronEdgeCaseTest, UnknownPid) {
  TestableVictron v;
  text_sensor::TextSensor device_type;
  v.set_device_type_text_sensor(&device_type);
  decode(v, "PID", "0x9999");
  EXPECT_EQ(device_type.state, "Unknown");
}

TEST(VictronEdgeCaseTest, FweVersionBetaSuffix) {
  TestableVictron v;
  text_sensor::TextSensor fwe;
  v.set_firmware_version_24bit_text_sensor(&fwe);
  decode(v, "FWE", "10945");
  EXPECT_EQ(fwe.state, "1.09-beta-45");
}

TEST(VictronEdgeCaseTest, FweVersionShortForm) {
  TestableVictron v;
  text_sensor::TextSensor fwe;
  v.set_firmware_version_24bit_text_sensor(&fwe);
  decode(v, "FWE", "1234");
  EXPECT_EQ(fwe.state, "1234");
}

// #289: '---' (BMV not synchronised, SmartShunt as DC monitor) and other non-numbers are unknown, not 0
TEST(VictronTextCornerCaseTest, DashesAndNonNumbersAreUnknown) {
  TestableVictron v;
  sensor::Sensor soc, ce, ttg, h1, h4, bat_v;
  v.set_state_of_charge_sensor(&soc);
  v.set_consumed_amp_hours_sensor(&ce);
  v.set_time_to_go_sensor(&ttg);
  v.set_depth_of_the_deepest_discharge_sensor(&h1);
  v.set_number_of_charge_cycles_sensor(&h4);
  v.set_battery_voltage_sensor(&bat_v);
  decode(v, "SOC", "---");
  decode(v, "CE", "---");
  decode(v, "TTG", "---");
  decode(v, "H1", "---");
  decode(v, "H4", "---");
  decode(v, "V", "");
  EXPECT_TRUE(std::isnan(soc.state));
  EXPECT_TRUE(std::isnan(ce.state));
  EXPECT_TRUE(std::isnan(ttg.state));
  EXPECT_TRUE(std::isnan(h1.state));
  EXPECT_TRUE(std::isnan(h4.state));
  EXPECT_TRUE(std::isnan(bat_v.state));
  decode(v, "V", "12x");
  EXPECT_TRUE(std::isnan(bat_v.state));
  decode(v, "V", "-12800");
  EXPECT_NEAR(bat_v.state, -12.8f, 0.001f);
}

// #289: TTG -1 means infinite (the battery is not discharging)
TEST(VictronTextCornerCaseTest, TimeToGoInfiniteIsUnknown) {
  TestableVictron v;
  sensor::Sensor ttg;
  v.set_time_to_go_sensor(&ttg);
  decode(v, "TTG", "-1");
  EXPECT_TRUE(std::isnan(ttg.state));
  decode(v, "TTG", "120");
  EXPECT_FLOAT_EQ(ttg.state, 120.0f);
}

// #289: a pause after complete lines discards the unfinished block
TEST(VictronTextCornerCaseTest, PauseBetweenLinesDiscardsTheBlock) {
  TestableVictron v;
  sensor::Sensor bat_v;
  v.set_battery_voltage_sensor(&bat_v);
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  const std::string text(bytes.begin(), bytes.end());
  const size_t cut = text.find("\r\n", text.find("\r\nV\t") + 2) + 2;  // ends after the V line
  feed(v, std::vector<uint8_t>(bytes.begin(), bytes.begin() + cut));
  ASSERT_TRUE(v.in_block_);
  ASSERT_FALSE(v.staged_numerics_.empty());
  expire_rx_timeout(v);
  EXPECT_FALSE(v.in_block_);
  EXPECT_TRUE(v.staged_numerics_.empty());
  EXPECT_FALSE(bat_v.has_state());
  // The next complete block is decoded
  process_frame(v, SMARTSOLAR_MPPT_FRAME);
  EXPECT_NEAR(bat_v.state, 12.45f, 0.001f);
}

// #289: bytes that waited in the UART buffer while loop() was blocked are not a gap
TEST(VictronTextCornerCaseTest, StalledLoopKeepsTheBlock) {
  TestableVictron v;
  sensor::Sensor bat_v;
  v.set_battery_voltage_sensor(&bat_v);
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  const size_t half = bytes.size() / 2;
  feed(v, std::vector<uint8_t>(bytes.begin(), bytes.begin() + half));
  v.uart_.inject(std::vector<uint8_t>(bytes.begin() + half, bytes.end()));
  v.last_rx_ = millis() - 1000;  // loop() was blocked, the rest is already buffered
  while (v.uart_.available() > 0)
    v.loop();
  EXPECT_NEAR(bat_v.state, 12.45f, 0.001f);
}

// #289: an overlong value drops only its own field
TEST(VictronTextCornerCaseTest, OverlongValueKeepsTheNextField) {
  TestableVictron v;
  sensor::Sensor bat_v;
  v.set_battery_voltage_sensor(&bat_v);
  feed(v, encode_frame(Frame{{"PID", "0xA053"}, {"SER#", std::string(100, 'X')}, {"V", "12800"}}));
  EXPECT_NEAR(bat_v.state, 12.8f, 0.001f);
}

// #289: FW / FWE in all forms of the protocol document
TEST(VictronTextCornerCaseTest, FirmwareVersionForms) {
  struct Case {
    const char *label;
    const char *value;
    const char *text;
  };
  static const Case CASES[] = {
      {"FWE", "0208FF", "2.08-official"},
      {"FWE", "208FF", "2.08-official"},
      {"FWE", "020801", "2.08-beta-01"},
      {"FW", "208", "2.08"},
      {"FW", "0208", "2.08"},
      {"FW", "C208", "2.08-rc-C"},
  };
  for (const auto &c : CASES) {
    TestableVictron v;
    text_sensor::TextSensor fw, fwe;
    v.set_firmware_version_text_sensor(&fw);
    v.set_firmware_version_24bit_text_sensor(&fwe);
    decode(v, c.label, c.value);
    EXPECT_EQ(std::string(c.label) == "FW" ? fw.state : fwe.state, c.text) << c.label << "=" << c.value;
  }
}

TEST(VictronEdgeCaseTest, OffReasonAllBits) {
  TestableVictron v;
  sensor::Sensor bitmask;
  text_sensor::TextSensor reason;
  v.set_off_reason_bitmask_sensor(&bitmask);
  v.set_off_reason_text_sensor(&reason);
  decode(v, "OR", "0x0000FFFF");
  EXPECT_FLOAT_EQ(bitmask.state, 65535.0f);
  EXPECT_EQ(reason.state, "No input power;Switched off (power switch);Switched off (device mode register);"
                          "Remote input;Protection active;Paygo;BMS;Engine shutdown detection;"
                          "Analysing input voltage;Unknown: Bit 10;Unknown: Bit 11;Unknown: Bit 12;"
                          "Unknown: Bit 13;Unknown: Bit 14;Unknown: Bit 15;Unknown: Bit 16");
}

TEST(VictronEdgeCaseTest, BatteryVoltage2And3) {
  TestableVictron v;
  sensor::Sensor v2, v3;
  v.set_battery_voltage_2_sensor(&v2);
  v.set_battery_voltage_3_sensor(&v3);
  decode(v, "V2", "13450");
  decode(v, "V3", "12300");
  EXPECT_NEAR(v2.state, 13.45f, 0.001f);
  EXPECT_NEAR(v3.state, 12.30f, 0.001f);
}

TEST(VictronEdgeCaseTest, BatteryCurrent2And3) {
  TestableVictron v;
  sensor::Sensor i2, i3;
  v.set_battery_current_2_sensor(&i2);
  v.set_battery_current_3_sensor(&i3);
  decode(v, "I2", "5000");
  decode(v, "I3", "-2500");
  EXPECT_NEAR(i2.state, 5.0f, 0.001f);
  EXPECT_NEAR(i3.state, -2.5f, 0.001f);
}

TEST(VictronEdgeCaseTest, AcOutApparentPower) {
  TestableVictron v;
  sensor::Sensor ac_s;
  v.set_ac_out_apparent_power_sensor(&ac_s);
  decode(v, "AC_OUT_S", "750");
  EXPECT_FLOAT_EQ(ac_s.state, 750.0f);
}

TEST(VictronEdgeCaseTest, AuxiliaryVoltageAlarmCounters) {
  TestableVictron v;
  sensor::Sensor h13, h14;
  v.set_number_of_low_auxiliary_voltage_alarms_sensor(&h13);
  v.set_number_of_high_auxiliary_voltage_alarms_sensor(&h14);
  decode(v, "H13", "3");
  decode(v, "H14", "7");
  EXPECT_FLOAT_EQ(h13.state, 3.0f);
  EXPECT_FLOAT_EQ(h14.state, 7.0f);
}

// ── Lookup table exhaustive coverage ─────────────────────────────────────────

TEST(VictronLookupTest, AllChargingModes) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"0", "Off"},
      {"1", "Low power"},
      {"2", "Fault"},
      {"3", "Bulk"},
      {"4", "Absorption"},
      {"5", "Float"},
      {"6", "Storage"},
      {"7", "Equalize (manual)"},
      {"9", "Inverting"},
      {"11", "Power supply"},
      {"245", "Starting-up"},
      {"246", "Repeated absorption"},
      {"247", "Auto equalize / Recondition"},
      {"248", "BatterySafe"},
      {"252", "External control"},
      {"99", "Unknown"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor cs_text;
    v.set_charging_mode_text_sensor(&cs_text);
    decode(v, "CS", tc.value);
    EXPECT_EQ(cs_text.state, tc.text) << "CS=" << tc.value;
  }
}

TEST(VictronLookupTest, AllErrorCodes) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"0", "No error"},
      {"2", "Battery voltage too high"},
      {"17", "Charger temperature too high"},
      {"18", "Charger over current"},
      {"19", "Charger current reversed"},
      {"20", "Bulk time limit exceeded"},
      {"21", "Current sensor issue"},
      {"26", "Terminals overheated"},
      {"28", "Converter issue"},
      {"33", "Input voltage too high (solar panel)"},
      {"34", "Input current too high (solar panel)"},
      {"38", "Input shutdown (excessive battery voltage)"},
      {"39", "Input shutdown (due to current flow during off mode)"},
      {"65", "Lost communication with one of devices"},
      {"66", "Synchronised charging device configuration issue"},
      {"67", "BMS connection lost"},
      {"68", "Network misconfigured"},
      {"116", "Factory calibration data lost"},
      {"117", "Invalid/incompatible firmware"},
      {"119", "User settings invalid"},
      {"99", "Unknown"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor err_text;
    v.set_error_text_sensor(&err_text);
    decode(v, "ERR", tc.value);
    EXPECT_EQ(err_text.state, tc.text) << "ERR=" << tc.value;
  }
}

TEST(VictronLookupTest, AllWarningCodes) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"0", "No warning"},          {"1", "Low Voltage"},
      {"2", "High Voltage"},        {"4", "Low SOC"},
      {"8", "Low Starter Voltage"}, {"16", "High Starter Voltage"},
      {"32", "Low Temperature"},    {"64", "High Temperature"},
      {"128", "Mid Voltage"},       {"256", "Overload"},
      {"512", "DC-ripple"},         {"1024", "Low V AC out"},
      {"2048", "High V AC out"},    {"4096", "Short Circuit"},
      {"8192", "BMS Lockout"},      {"3", "Low Voltage, High Voltage"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor warn_text;
    v.set_warning_text_sensor(&warn_text);
    decode(v, "WARN", tc.value);
    EXPECT_EQ(warn_text.state, tc.text) << "WARN=" << tc.value;
  }
}

// AR is a bit mask: every active alarm is listed (issue #53)
TEST(VictronLookupTest, AlarmReasonBitmask) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"0", "No alarm"},
      {"1", "Low Voltage"},
      {"4", "Low SOC"},
      {"5", "Low Voltage, Low SOC"},
      {"8192", "BMS Lockout"},
      {"12352", "High Temperature, Short Circuit, BMS Lockout"},
      {"16384", "Unknown 0x4000"},
      {"16385", "Low Voltage, Unknown 0x4000"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor ar;
    v.set_alarm_reason_text_sensor(&ar);
    decode(v, "AR", tc.value);
    EXPECT_EQ(ar.state, tc.text) << "AR=" << tc.value;
  }
}

// #295: values known from Victron's public data, beyond the VE.Direct protocol document
TEST(VictronLookupTest, VictronPublicDataTables) {
  struct Case {
    const char *label;
    const char *value;
    const char *text;
  };
  static const Case CASES[] = {
      {"ERR", "1", "Battery temperature too high"},
      {"ERR", "14", "Battery temperature too low"},
      {"ERR", "37", "Input voltage absent"},
      {"ERR", "58", "Inverter bridge fault"},
      {"ERR", "122", "Non-volatile history data invalid"},
      {"ERR", "22", "Internal temperature sensor failure"},
      {"ERR", "23", "Internal temperature sensor failure"},
      {"ERR", "201", "Internal DC voltage error"},
      {"ERR", "202", "Internal GFCI sensor error"},
      {"ERR", "203", "Internal supply voltage error"},
      {"ERR", "215", "Internal supply voltage error"},
      {"ERR", "2", "Battery voltage too high"},
      {"CS", "8", "Passthru"},
      {"CS", "10", "Assisting"},
      {"CS", "242", "Reverse charging blocked"},
      {"CS", "243", "Reverse charging"},
      {"CS", "244", "Sustain"},
      {"CS", "249", "Load detect"},
      {"CS", "250", "Blocked"},
      {"CS", "251", "Test"},
      {"MPPT", "255", "Not available"},
      {"PID", "0xA350", "Phoenix Smart IP43 Charger 12|50 (1+1) 120-240V"},
      {"PID", "0xA401", "Inverter RS Solar 48V 6000VA"},
      {"PID", "0xA443", "Multi RS Solar 48V 6000VA"},
      {"PID", "0xC030", "SmartShunt IP65 500A/50mV"},
      {"PID", "0xA3F9", "Orion XS"},
      {"PID", "0xA3F0", "Orion XS 12V/12V-50A"},
      {"PID", "0xA07F", "All-In-1 SmartSolar MPPT 75/15 12V"},
      {"PID", "0xA080", "SmartSolar MPPT 250|60 rev3"},
      {"PID", "0xA081", "SmartSolar MPPT 250|70 rev3"},
      {"PID", "0xA078", "BlueSolar MPPT 150|35 rev3"},
      {"PID", "0xA117", "BlueSolar MPPT VE.Can 150|100 rev2"},
      {"PID", "0xA2F9", "Phoenix Inverter 12V 1200VA 120Vac 64k HS"},
      {"PID", "0x0200", "BMV-600S"},
  };
  for (const auto &c : CASES) {
    TestableVictron v;
    text_sensor::TextSensor err, cs, mppt, pid;
    v.set_error_text_sensor(&err);
    v.set_charging_mode_text_sensor(&cs);
    v.set_tracking_mode_text_sensor(&mppt);
    v.set_device_type_text_sensor(&pid);
    decode(v, c.label, c.value);
    const std::string label = c.label;
    const std::string &state = label == "ERR"    ? err.state
                               : label == "CS"   ? cs.state
                               : label == "MPPT" ? mppt.state
                                                 : pid.state;
    EXPECT_EQ(state, c.text) << c.label << "=" << c.value;
  }
}

TEST(VictronLookupTest, AllDcMonitorModes) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"-9", "Solar charger"},   {"-8", "Wind turbine"},
      {"-7", "Shaft generator"}, {"-6", "Alternator"},
      {"-5", "Fuel cell"},       {"-4", "Water generator"},
      {"-3", "DC/DC charger"},   {"-2", "AC charger"},
      {"-1", "Generic source"},  {"0", "Battery monitor (BMV)"},
      {"1", "Generic load"},     {"2", "Electric drive"},
      {"3", "Fridge"},           {"4", "Water pump"},
      {"5", "Bilge pump"},       {"6", "DC system"},
      {"7", "Inverter"},         {"8", "Water heater"},
      {"99", "Unknown"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor mon_text;
    v.set_dc_monitor_mode_text_sensor(&mon_text);
    decode(v, "MON", tc.value);
    EXPECT_EQ(mon_text.state, tc.text) << "MON=" << tc.value;
  }
}

TEST(VictronLookupTest, AllDeviceModes) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"0", "Off"}, {"1", "Charger"}, {"2", "On"}, {"4", "Off"}, {"5", "Eco"}, {"253", "Hibernate"}, {"9", "Unknown"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor mode_text;
    v.set_device_mode_text_sensor(&mode_text);
    decode(v, "MODE", tc.value);
    EXPECT_EQ(mode_text.state, tc.text) << "MODE=" << tc.value;
  }
}

TEST(VictronLookupTest, AllTrackingModes) {
  struct TestCase {
    const char *value;
    const char *text;
  };
  static const TestCase CASES[] = {
      {"0", "Off"},
      {"1", "Limited"},
      {"2", "Active"},
      {"9", "Unknown"},
  };
  for (const auto &tc : CASES) {
    TestableVictron v;
    text_sensor::TextSensor mppt_text;
    v.set_tracking_mode_text_sensor(&mppt_text);
    decode(v, "MPPT", tc.value);
    EXPECT_EQ(mppt_text.state, tc.text) << "MPPT=" << tc.value;
  }
}

// ── Checksum validation (byte stream through loop()) ─────────────────────────

class VictronChecksumTest : public ::testing::Test {
 protected:
  void SetUp() override {
    this->v_.set_battery_voltage_sensor(&this->bat_v_);
    this->v_.set_panel_voltage_sensor(&this->vpv_);
    this->v_.set_load_state_binary_sensor(&this->load_);
    this->v_.set_serial_number_text_sensor(&this->serial_);
    this->bat_v_.add_on_state_callback([this](float state) { this->bat_v_history_.push_back(state); });
  }

  bool bat_v_was_published_(float value) const {
    return std::any_of(this->bat_v_history_.begin(), this->bat_v_history_.end(),
                       [value](float state) { return std::fabs(state - value) < 0.001f; });
  }

  static Frame mppt_frame(const char *voltage) {
    Frame frame = to_frame(SMARTSOLAR_MPPT_FRAME);
    for (auto &[label, value] : frame) {
      if (label == "V")
        value = voltage;
    }
    return frame;
  }

  static void replace(std::vector<uint8_t> &bytes, const std::string &from, const std::string &to) {
    auto it = std::search(bytes.begin(), bytes.end(), from.begin(), from.end());
    ASSERT_NE(it, bytes.end()) << "pattern not found: " << from;
    it = bytes.erase(it, it + from.size());
    bytes.insert(it, to.begin(), to.end());
  }

  // Appends a padding field (ignored by the parser) chosen so that the frame's
  // checksum byte equals `checksum`.
  static std::vector<uint8_t> frame_with_checksum_byte(uint8_t checksum) {
    // Three printable characters cover every residue modulo 256.
    for (char a = '!'; a <= '~'; a++) {
      for (char b = '!'; b <= '~'; b++) {
        Frame frame = mppt_frame("12450");
        frame.emplace_back("PAD", std::string{a, b, b});
        auto bytes = encode_frame(frame);
        if (bytes.back() == checksum)
          return bytes;
      }
    }
    ADD_FAILURE() << "no padding found for checksum byte " << static_cast<int>(checksum);
    return {};
  }

  TestableVictron v_;
  sensor::Sensor bat_v_, vpv_;
  std::vector<float> bat_v_history_;
  binary_sensor::BinarySensor load_;
  text_sensor::TextSensor serial_;
};

TEST_F(VictronChecksumTest, ValidationEnabledByDefault) {
  auto bytes = encode_frame(mppt_frame("12450"));
  replace(bytes, "V\t12450", "V\t66600");
  feed(this->v_, bytes);

  EXPECT_FALSE(this->bat_v_.has_state());
}

TEST_F(VictronChecksumTest, ValidFramePublishesAllValues) {
  feed(this->v_, encode_frame(mppt_frame("12450")));

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
  EXPECT_NEAR(this->vpv_.state, 0.01f, 0.001f);
  EXPECT_TRUE(this->load_.state);
  EXPECT_EQ(this->serial_.state, "HQ1942K7LJ8");
}

TEST_F(VictronChecksumTest, NothingPublishedBeforeChecksumByte) {
  auto bytes = encode_frame(mppt_frame("12450"));
  const uint8_t checksum = bytes.back();
  bytes.pop_back();
  feed(this->v_, bytes);

  EXPECT_FALSE(this->bat_v_.has_state());
  EXPECT_FALSE(this->load_.has_state());
  EXPECT_FALSE(this->serial_.has_state());

  feed(this->v_, {checksum});

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
  EXPECT_TRUE(this->load_.state);
  EXPECT_EQ(this->serial_.state, "HQ1942K7LJ8");
}

TEST_F(VictronChecksumTest, ConsecutiveFramesUpdateValues) {
  feed(this->v_, encode_frame(mppt_frame("12450")));
  feed(this->v_, encode_frame(mppt_frame("12460")));

  EXPECT_NEAR(this->bat_v_.state, 12.46f, 0.001f);
  EXPECT_EQ(this->bat_v_history_.size(), 2u);
}

TEST_F(VictronChecksumTest, CorruptedValueIsDropped) {
  feed(this->v_, encode_frame(mppt_frame("12450")));

  auto bytes = encode_frame(mppt_frame("12460"));
  replace(bytes, "V\t12460", "V\t66600");
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
}

TEST_F(VictronChecksumTest, WrongChecksumByteIsDropped) {
  feed(this->v_, encode_frame(mppt_frame("12450")));

  auto bytes = encode_frame(mppt_frame("55500"));
  bytes.back()++;
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
}

TEST_F(VictronChecksumTest, MissingByteIsDropped) {
  feed(this->v_, encode_frame(mppt_frame("12450")));

  auto bytes = encode_frame(mppt_frame("44400"));
  replace(bytes, "LOAD\tON", "LOAD\tO");
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
  EXPECT_TRUE(this->load_.state);
}

TEST_F(VictronChecksumTest, DroppedFrameDoesNotAffectNextFrame) {
  auto bad = encode_frame(mppt_frame("66600"));
  bad.back()++;
  feed(this->v_, bad);
  feed(this->v_, encode_frame(mppt_frame("12460")));

  EXPECT_NEAR(this->bat_v_.state, 12.46f, 0.001f);
  EXPECT_FALSE(this->bat_v_was_published_(66.6f));
}

TEST_F(VictronChecksumTest, ReceiverStartingMidFrameRecovers) {
  const auto first = encode_frame(mppt_frame("77700"));
  feed(this->v_, std::vector<uint8_t>(first.begin() + first.size() / 2, first.end()));
  EXPECT_FALSE(this->bat_v_.has_state());

  feed(this->v_, encode_frame(mppt_frame("12460")));
  EXPECT_NEAR(this->bat_v_.state, 12.46f, 0.001f);
  EXPECT_FALSE(this->bat_v_was_published_(77.7f));
}

TEST_F(VictronChecksumTest, TruncatedFrameIsDiscardedAfterTimeout) {
  const auto truncated = encode_frame(mppt_frame("77700"));
  // Cut inside the value of "VPV", after the complete "V" field.
  const std::string marker = "\r\nVPV\t1";
  auto cut = std::search(truncated.begin(), truncated.end(), marker.begin(), marker.end());
  ASSERT_NE(cut, truncated.end());
  feed(this->v_, std::vector<uint8_t>(truncated.begin(), cut + marker.size()));
  expire_rx_timeout(this->v_);

  feed(this->v_, encode_frame(mppt_frame("12460")));

  EXPECT_NEAR(this->bat_v_.state, 12.46f, 0.001f);
  EXPECT_FALSE(this->bat_v_was_published_(77.7f));
}

TEST_F(VictronChecksumTest, FrameDeliveredByteByByte) {
  for (uint8_t c : encode_frame(mppt_frame("12450")))
    feed(this->v_, {c});

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
}

TEST_F(VictronChecksumTest, FrameLongerThanLoopReadBudget) {
  const auto bytes = encode_frame(to_frame(BMV712_FRAME));
  ASSERT_GT(bytes.size(), 128u);

  this->v_.uart_.inject(bytes);
  this->v_.loop();
  EXPECT_FALSE(this->bat_v_.has_state());

  while (this->v_.uart_.available() > 0)
    this->v_.loop();
  EXPECT_TRUE(this->bat_v_.has_state());
}

TEST_F(VictronChecksumTest, HexFrameBetweenTextFramesIsIgnored) {
  auto bytes = encode_frame(mppt_frame("12450"));
  const std::string hex = ":A0922001C0004\n";
  bytes.insert(bytes.end(), hex.begin(), hex.end());
  feed(this->v_, bytes);
  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);

  feed(this->v_, encode_frame(mppt_frame("12460")));
  EXPECT_NEAR(this->bat_v_.state, 12.46f, 0.001f);
}

// Asynchronous HEX messages may interrupt a text frame anywhere except the
// checksum byte. The text frame is resumed and its checksum excludes the HEX bytes.
TEST_F(VictronChecksumTest, HexFrameInsideTextFrameKeepsTextFrame) {
  const std::string hex = ":A0102000543\n";
  const std::vector<std::pair<std::string, std::string>> positions = {
      {"V\t12450", "V\t124" + hex + "50"},      // inside a value
      {"\r\nLOAD", hex + "\r\nLOAD"},           // after a value
      {"\r\nLOAD", "\r\n" + hex + "LOAD"},      // before a label
      {"\r\nLOAD", "\r\nLO" + hex + "AD"},      // inside a label
      {"\r\nChecksum", hex + "\r\nChecksum"},   // before the checksum field
      {"Checksum\t", "Checksum" + hex + "\t"},  // inside the checksum label
  };
  for (const auto &[from, to] : positions) {
    TestableVictron v;
    sensor::Sensor bat_v;
    binary_sensor::BinarySensor load;
    text_sensor::TextSensor serial;
    v.set_battery_voltage_sensor(&bat_v);
    v.set_load_state_binary_sensor(&load);
    v.set_serial_number_text_sensor(&serial);

    auto bytes = encode_frame(mppt_frame("12450"));
    replace(bytes, from, to);
    feed(v, bytes);

    EXPECT_NEAR(bat_v.state, 12.45f, 0.001f) << to;
    EXPECT_TRUE(load.state) << to;
    EXPECT_EQ(serial.state, "HQ1942K7LJ8") << to;
  }
}

TEST_F(VictronChecksumTest, HexFrameInsideTextFrameByteByByte) {
  auto bytes = encode_frame(mppt_frame("12450"));
  replace(bytes, "\r\nLOAD", "\r\n:A0102000543\nLOAD");
  for (uint8_t c : bytes)
    feed(this->v_, {c});

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
  EXPECT_TRUE(this->load_.state);
}

TEST_F(VictronChecksumTest, InvalidHexFrameInsideTextFrameKeepsTextFrame) {
  // The demux only delimits HEX frames, their content does not affect Text-mode
  auto bytes = encode_frame(mppt_frame("12450"));
  replace(bytes, "\r\nLOAD", "\r\n:4AAAAFF\n:Z\nLOAD");
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
}

TEST_F(VictronChecksumTest, ConsecutiveHexFramesInsideTextFrame) {
  auto bytes = encode_frame(mppt_frame("12450"));
  replace(bytes, "\r\nLOAD", "\r\n:A0102000543\n:A0102000543\n:154\nLOAD");
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
}

TEST_F(VictronChecksumTest, OverlongHexFrameDropsTextFrame) {
  // A lost '\n' must not swallow the following text frames
  auto bytes = encode_frame(mppt_frame("66600"));
  replace(bytes, "\r\nLOAD", "\r\n:A" + std::string(600, '0') + "LOAD");
  feed(this->v_, bytes);
  EXPECT_FALSE(this->bat_v_.has_state());

  feed(this->v_, encode_frame(mppt_frame("12460")));
  EXPECT_EQ(this->bat_v_history_, std::vector<float>{12.46f});
}

TEST_F(VictronChecksumTest, TruncatedHexFrameIsDiscardedAfterTimeout) {
  const std::string hex = ":A01020005";
  feed(this->v_, std::vector<uint8_t>(hex.begin(), hex.end()));
  expire_rx_timeout(this->v_);

  feed(this->v_, encode_frame(mppt_frame("12460")));
  EXPECT_NEAR(this->bat_v_.state, 12.46f, 0.001f);
}

TEST_F(VictronChecksumTest, ChecksumByteMayBeAControlCharacter) {
  for (uint8_t checksum : {uint8_t('\r'), uint8_t('\n'), uint8_t('\t'), uint8_t(':'), uint8_t(0x00), uint8_t(0xFF)}) {
    TestableVictron v;
    sensor::Sensor bat_v;
    v.set_battery_voltage_sensor(&bat_v);

    const auto bytes = frame_with_checksum_byte(checksum);
    ASSERT_FALSE(bytes.empty());
    feed(v, bytes);
    feed(v, encode_frame(mppt_frame("12460")));

    EXPECT_NEAR(bat_v.state, 12.46f, 0.001f) << "checksum byte 0x" << std::hex << static_cast<int>(checksum);
  }
}

// ── Checksum validation disabled (legacy behaviour) ──────────────────────────

TEST_F(VictronChecksumTest, DisabledValidationPublishesCorruptedFrame) {
  this->v_.set_validate_checksum(false);

  auto bytes = encode_frame(mppt_frame("12460"));
  replace(bytes, "V\t12460", "V\t66600");
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 66.6f, 0.001f);
}

TEST_F(VictronChecksumTest, DisabledValidationPublishesPerField) {
  this->v_.set_validate_checksum(false);

  auto bytes = encode_frame(mppt_frame("12450"));
  bytes.pop_back();
  feed(this->v_, bytes);

  EXPECT_NEAR(this->bat_v_.state, 12.45f, 0.001f);
}

// ── Throttle ─────────────────────────────────────────────────────────────────

class VictronThrottleTest : public ::testing::Test {
 protected:
  void SetUp() override {
    this->v_.set_battery_voltage_sensor(&this->bat_v_);
    this->v_.set_cumulative_amp_hours_drawn_sensor(&this->h6_);
    this->bat_v_.add_on_state_callback([this](float state) { this->bat_v_history_.push_back(state); });
    this->h6_.add_on_state_callback([this](float state) { this->h6_history_.push_back(state); });
  }

  static std::vector<uint8_t> mppt(const char *voltage) {
    Frame frame = to_frame(SMARTSOLAR_MPPT_FRAME);
    for (auto &[label, value] : frame) {
      if (label == "V")
        value = voltage;
    }
    return encode_frame(frame);
  }

  // Devices with many fields (e.g. BMV-70x/712, SmartShunt) split their data
  // into several blocks, each terminated by its own checksum.
  static std::vector<uint8_t> bmv712_block(bool history) {
    Frame frame;
    for (const auto &kv : BMV712_FRAME) {
      if (std::string(kv.label).starts_with('H') == history)
        frame.emplace_back(kv.label, kv.value);
    }
    return encode_frame(frame);
  }

  static std::vector<uint8_t> bmv712_blocks() {
    auto bytes = bmv712_block(false);
    auto tail = bmv712_block(true);
    bytes.insert(bytes.end(), tail.begin(), tail.end());
    return bytes;
  }

  TestableVictron v_;
  sensor::Sensor bat_v_, h6_;
  std::vector<float> bat_v_history_, h6_history_;
};

TEST_F(VictronThrottleTest, NoThrottlePublishesEveryBlock) {
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12460"));

  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.46f}));
}

TEST_F(VictronThrottleTest, FirstBlockIsPublishedImmediately) {
  this->v_.set_throttle(60000);
  feed(this->v_, mppt("12450"));

  EXPECT_EQ(this->bat_v_history_, std::vector<float>{12.45f});
}

TEST_F(VictronThrottleTest, BlocksWithinIntervalAreSkipped) {
  this->v_.set_throttle(3000);
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12460"));
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12470"));
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12480"));

  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.48f}));
}

TEST_F(VictronThrottleTest, EveryBlockTypeIsPublishedOncePerInterval) {
  this->v_.set_throttle(10000);
  for (int second = 0; second < 21; second++) {
    feed(this->v_, bmv712_blocks());
    advance_time(this->v_, 1000);
  }

  // Published at 0 s, 10 s and 20 s
  EXPECT_EQ(this->bat_v_history_.size(), 3u);
  EXPECT_EQ(this->h6_history_.size(), 3u);
}

TEST_F(VictronThrottleTest, BlocksSpreadOverTheSecond) {
  // SmartShunt timing (#220): the history block and the main block are sent
  // about 500 ms apart.
  this->v_.set_throttle(5000);
  for (int second = 0; second < 11; second++) {
    feed(this->v_, bmv712_block(true));
    advance_time(this->v_, 510);
    feed(this->v_, bmv712_block(false));
    advance_time(this->v_, 490);
  }

  // Published at 0 s, 5 s and 10 s
  EXPECT_EQ(this->bat_v_history_.size(), 3u);
  EXPECT_EQ(this->h6_history_.size(), 3u);
}

TEST_F(VictronThrottleTest, JitterDoesNotDelayDueBlock) {
  this->v_.set_throttle(2000);
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 1010);
  feed(this->v_, mppt("12460"));
  advance_time(this->v_, 980);
  feed(this->v_, mppt("12470"));

  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.47f}));
}

TEST_F(VictronThrottleTest, ThrottleBelowOneSecondPublishesEveryBlock) {
  this->v_.set_throttle(500);
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12460"));

  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.46f}));
}

TEST_F(VictronThrottleTest, FractionalThrottleIsRoundedDeterministically) {
  // 1500 ms is rounded up to two periods: jitter around the one second period
  // must not decide whether a block is published.
  this->v_.set_throttle(1500);
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 1001);
  feed(this->v_, mppt("12460"));
  advance_time(this->v_, 999);
  feed(this->v_, mppt("12470"));
  advance_time(this->v_, 1001);
  feed(this->v_, mppt("12480"));
  advance_time(this->v_, 999);
  feed(this->v_, mppt("12490"));

  // Published at 0 s, 2 s and 4 s
  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.47f, 12.49f}));
}

TEST_F(VictronThrottleTest, ThrottleIsRoundedToNearestSecond) {
  // 2499 ms is rounded down to two periods, 2500 ms up to three.
  for (auto [throttle, expected] : {std::pair{2499u, 4u}, std::pair{2500u, 3u}}) {
    TestableVictron v;
    sensor::Sensor bat_v;
    size_t published = 0;
    v.set_battery_voltage_sensor(&bat_v);
    bat_v.add_on_state_callback([&published](float) { published++; });
    v.set_throttle(throttle);
    for (int second = 0; second < 7; second++) {
      feed(v, mppt("12450"));
      advance_time(v, second % 2 ? 1001 : 999);
    }

    EXPECT_EQ(published, expected) << "throttle " << throttle;
  }
}

TEST_F(VictronThrottleTest, DroppedBlockDoesNotConsumeInterval) {
  this->v_.set_throttle(3000);
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 3000);
  auto bad = mppt("66600");
  bad.back()++;
  feed(this->v_, bad);
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12460"));

  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.46f}));
}

TEST_F(VictronThrottleTest, PartialBlockAfterBootDoesNotAffectThrottle) {
  this->v_.set_throttle(3000);
  // Receiver starts in the middle of a block: its first label is "H7"
  const auto block = bmv712_block(true);
  const std::string marker = "\r\nH7\t";
  auto start = std::search(block.begin(), block.end(), marker.begin(), marker.end());
  ASSERT_NE(start, block.end());
  feed(this->v_, std::vector<uint8_t>(start, block.end()));

  for (int second = 0; second < 4; second++) {
    feed(this->v_, bmv712_blocks());
    advance_time(this->v_, 1000);
  }

  // Published at 0 s and 3 s
  EXPECT_EQ(this->bat_v_history_.size(), 2u);
  EXPECT_EQ(this->h6_history_.size(), 2u);
}

TEST_F(VictronThrottleTest, MoreBlockTypesThanSlotsAreStillPublished) {
  this->v_.set_validate_checksum(false);
  this->v_.set_throttle(10000);
  // Blocks with changing first labels evict each other from the throttle table
  for (const char *first : {"A1", "A2", "A3", "A4", "A5"}) {
    feed(this->v_, encode_frame(Frame{{first, "0"}, {"V", "12450"}}));
    advance_time(this->v_, 100);
  }

  EXPECT_EQ(this->bat_v_history_.size(), 5u);
}

TEST_F(VictronThrottleTest, LeastRecentlyPublishedBlockTypeIsEvicted) {
  this->v_.set_throttle(10000);
  auto block = [](const char *first) { return encode_frame(Frame{{first, "0"}, {"V", "12450"}}); };
  // Fill all four slots
  for (const char *first : {"A1", "A2", "A3", "A4"}) {
    feed(this->v_, block(first));
    advance_time(this->v_, 100);
  }
  advance_time(this->v_, 9600);
  feed(this->v_, block("A1"));  // due again, A2 is now the least recently published type
  advance_time(this->v_, 100);
  feed(this->v_, block("A5"));  // new type, evicts A2
  advance_time(this->v_, 100);
  feed(this->v_, block("A1"));  // still tracked: throttled
  advance_time(this->v_, 100);
  feed(this->v_, block("A2"));  // evicted: published

  EXPECT_EQ(this->bat_v_history_.size(), 7u);
}

TEST_F(VictronThrottleTest, LoneChecksumLineIsNotABlock) {
  this->v_.set_throttle(10000);
  // Receiver starts right before the checksum line of a block
  feed(this->v_, encode_frame(Frame{}));

  for (const auto &entry : this->v_.block_throttles_)
    EXPECT_FALSE(entry.used);
}

TEST_F(VictronThrottleTest, WithoutValidationBlocksWithinIntervalAreSkipped) {
  this->v_.set_validate_checksum(false);
  this->v_.set_throttle(3000);
  feed(this->v_, mppt("12450"));
  advance_time(this->v_, 1000);
  feed(this->v_, mppt("12460"));
  advance_time(this->v_, 2000);
  feed(this->v_, mppt("12470"));

  EXPECT_EQ(this->bat_v_history_, (std::vector<float>{12.45f, 12.47f}));
}

TEST_F(VictronThrottleTest, WithoutValidationBlocksSpreadOverTheSecond) {
  this->v_.set_validate_checksum(false);
  this->v_.set_throttle(5000);
  for (int second = 0; second < 11; second++) {
    feed(this->v_, bmv712_block(true));
    advance_time(this->v_, 510);
    feed(this->v_, bmv712_block(false));
    advance_time(this->v_, 490);
  }

  EXPECT_EQ(this->bat_v_history_.size(), 3u);
  EXPECT_EQ(this->h6_history_.size(), 3u);
}

// ── Data timeout (issue #107) ────────────────────────────────────────────────

class VictronDataTimeoutTest : public ::testing::Test {
 protected:
  void SetUp() override {
    this->v_.fake_clock = true;
    this->v_.clock = 1000;
    this->v_.set_data_timeout(120000);
    this->v_.set_battery_voltage_sensor(&this->bat_v_);
    this->v_.add_timeout_sensor(&this->bat_v_);
  }
  void block_(const char *voltage) { feed(this->v_, encode_frame(Frame{{"PID", "0xA053"}, {"V", voltage}})); }
  void wait_(uint32_t ms) {
    this->v_.clock += ms;
    this->v_.loop();
  }

  TestableVictron v_;
  sensor::Sensor bat_v_;
};

TEST_F(VictronDataTimeoutTest, SensorsBecomeUnknownWithoutData) {
  this->block_("12800");
  EXPECT_NEAR(this->bat_v_.state, 12.8f, 0.001f);
  this->wait_(119000);
  EXPECT_NEAR(this->bat_v_.state, 12.8f, 0.001f);
  this->wait_(1000);
  EXPECT_TRUE(std::isnan(this->bat_v_.state));
}

TEST_F(VictronDataTimeoutTest, NewDataRestoresValuesAndRestartsTimer) {
  this->block_("12800");
  this->wait_(120000);
  ASSERT_TRUE(std::isnan(this->bat_v_.state));
  this->block_("13100");
  EXPECT_NEAR(this->bat_v_.state, 13.1f, 0.001f);
  this->wait_(119000);
  EXPECT_NEAR(this->bat_v_.state, 13.1f, 0.001f);
  this->wait_(1000);
  EXPECT_TRUE(std::isnan(this->bat_v_.state));
}

TEST_F(VictronDataTimeoutTest, ThrottledBlocksKeepValues) {
  this->v_.set_throttle(600000);
  this->block_("12800");
  for (int i = 0; i < 5; i++) {
    this->wait_(60000);
    this->block_("13500");  // throttled, not published
  }
  EXPECT_NEAR(this->bat_v_.state, 12.8f, 0.001f);
}

TEST_F(VictronDataTimeoutTest, CorruptedBlocksDoNotCount) {
  this->block_("12800");
  this->wait_(60000);
  auto bytes = encode_frame(Frame{{"PID", "0xA053"}, {"V", "12900"}});
  bytes.back() ^= 0x01;  // wrong checksum
  feed(this->v_, bytes);
  this->wait_(60000);
  EXPECT_TRUE(std::isnan(this->bat_v_.state));
}

TEST_F(VictronDataTimeoutTest, NothingPublishedBeforeTheFirstBlock) {
  this->wait_(300000);
  EXPECT_FALSE(this->bat_v_.has_state());
}

// invalidate_state() exists since ESPHome 2025.7.0; the unit tests run on a current version
TEST_F(VictronDataTimeoutTest, BinarySensorsBecomeUnknownWithoutData) {
  binary_sensor::BinarySensor load;
  this->v_.set_load_state_binary_sensor(&load);
  this->v_.add_timeout_binary_sensor(&load);
  feed(this->v_, encode_frame(Frame{{"PID", "0xA053"}, {"LOAD", "ON"}}));
  ASSERT_TRUE(load.has_state());
  EXPECT_TRUE(load.state);
  this->wait_(120000);
  EXPECT_FALSE(load.has_state());
  // The same value as before the timeout is published again
  feed(this->v_, encode_frame(Frame{{"PID", "0xA053"}, {"LOAD", "ON"}}));
  EXPECT_TRUE(load.has_state());
  EXPECT_TRUE(load.state);
}

TEST_F(VictronDataTimeoutTest, ZeroDisables) {
  this->v_.set_data_timeout(0);
  this->block_("12800");
  this->wait_(600000);
  EXPECT_NEAR(this->bat_v_.state, 12.8f, 0.001f);
}

}  // namespace esphome::victron::testing
