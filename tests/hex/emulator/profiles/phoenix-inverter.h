#pragma once
// Generated from tools/vedirect_hex/profiles/phoenix-inverter.yaml
// by `python -m tools.vedirect_hex gen-emulator`. Do not edit.
#include "hex_emulator.h"

namespace vedirect_emu::profile_phoenix_inverter {

static const uint8_t INIT_EB99[] = {0x00};
static const uint8_t INIT_0004[] = {0x00};
static const uint8_t INIT_0100[] = {0x00, 0x01, 0xA2, 0xFE};
static const uint8_t INIT_0101[] = {0x00, 0x01, 0x00};
static const uint8_t INIT_0102[] = {0x00, 0x19, 0x41, 0x00};
static const uint8_t INIT_010A[] = {0x48, 0x51, 0x31, 0x34, 0x31, 0x31, 0x31, 0x32, 0x33, 0x34, 0x35};
static const uint8_t INIT_010B[] = {0x50, 0x68, 0x6F, 0x65, 0x6E, 0x69, 0x78, 0x20, 0x49, 0x6E, 0x76, 0x65, 0x72, 0x74, 0x65, 0x72, 0x20, 0x31, 0x32, 0x56, 0x20, 0x32, 0x35, 0x30, 0x56, 0x41, 0x20, 0x32, 0x33, 0x30, 0x56, 0x61, 0x63};
static const uint8_t INIT_2203[] = {0xFA, 0x00};
static const uint8_t INIT_0140[] = {0x00, 0x01, 0x00, 0x00};
static const uint8_t INIT_0150[] = {0x00, 0x00, 0x00, 0x00};
static const uint8_t INIT_2202[] = {0xE6};
static const uint8_t INIT_EDEF[] = {0x0C};
static const uint8_t INIT_0201[] = {0x09};
static const uint8_t INIT_0207[] = {0x00, 0x00, 0x00, 0x00};
static const uint8_t INIT_031C[] = {0x01, 0x00};
static const uint8_t INIT_031E[] = {0x01, 0x00};
static const uint8_t INIT_0090[] = {0x01};
static const uint8_t INIT_0200[] = {0x02};
static const uint8_t INIT_EC41[] = {0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t INIT_1040[] = {0x40, 0xE2, 0x01, 0x00};
static const uint8_t INIT_1041[] = {0xD2, 0x04, 0x00, 0x00};
static const uint8_t INIT_2201[] = {0x32, 0x00};
static const uint8_t INIT_2200[] = {0xD8, 0x59};
static const uint8_t INIT_2205[] = {0x7E, 0x04, 0x00, 0x00};
static const uint8_t INIT_EB4E[] = {0x88, 0x13};
static const uint8_t INIT_ED8D[] = {0xE2, 0x04};
static const uint8_t INIT_0230[] = {0xD8, 0x59};
static const uint8_t INIT_0231[] = {0x08, 0x52};
static const uint8_t INIT_0232[] = {0xD4, 0x62};
static const uint8_t INIT_2206[] = {0x19, 0x00};
static const uint8_t INIT_2207[] = {0x28, 0x00};
static const uint8_t INIT_EB03[] = {0x01};
static const uint8_t INIT_EB04[] = {0x64, 0x00};
static const uint8_t INIT_EB06[] = {0x0C};
static const uint8_t INIT_EB10[] = {0x04};
static const uint8_t INIT_2210[] = {0xA2, 0x03};
static const uint8_t INIT_0320[] = {0x42, 0x04};
static const uint8_t INIT_0321[] = {0xB0, 0x04};
static const uint8_t INIT_2211[] = {0x84, 0x03};
static const uint8_t INIT_2212[] = {0x40, 0x06};
static const uint8_t INIT_EBBA[] = {0x00};
static const uint8_t INIT_EBB7[] = {0x00, 0x00};
static const uint8_t INIT_EBB5[] = {0x00, 0x00};
static const uint8_t INIT_EBB3[] = {0x00, 0x00};
static const uint8_t INIT_EBB2[] = {0x00, 0x00};
static const uint8_t INIT_EBB1[] = {0x04, 0x29};
static const uint8_t INIT_034E[] = {0x00};
static const uint8_t INIT_034F[] = {0x04};

static const RegDef REGS[] = {
    {0xEB99, Type::UN8, ACCESS_W, true, false, true, true, 0, 4, false, 0, INIT_EB99, 1},  // nvm_command
    {0x0004, Type::UN8, ACCESS_W, false, false, false, false, 0, 0, false, 0, INIT_0004, 1},  // restore_default
    {0x0100, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0100, 4},  // product_id
    {0x0101, Type::UN24, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0101, 3},  // product_revision
    {0x0102, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0102, 4},  // app_version
    {0x010A, Type::STRING, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_010A, 11},  // serial_number
    {0x010B, Type::STRING, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_010B, 33},  // model_name
    {0x2203, Type::SN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2203, 2},  // ac_out_rated_power
    {0x0140, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0140, 4},  // capabilities1
    {0x0150, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0150, 4},  // capabilities_ble
    {0x2202, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2202, 1},  // ac_out_nom_voltage
    {0xEDEF, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EDEF, 1},  // bat_voltage
    {0x0201, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0201, 1},  // device_state
    {0x0207, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0207, 4},  // device_off_reason_2
    {0x031C, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_031C, 2},  // warning_reason
    {0x031E, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_031E, 2},  // alarm_reason
    {0x0090, Type::UN8, ACCESS_RW, false, false, true, true, 0, 1, false, 0, INIT_0090, 1},  // ble_mode
    {0x0200, Type::UN8, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_0200, 1},  // device_mode
    {0xEC41, Type::UN32, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EC41, 4},  // settings_changed
    {0x1040, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_1040, 4},  // history_time
    {0x1041, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_1041, 4},  // history_energy
    {0x2201, Type::SN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2201, 2},  // ac_out_current
    {0x2200, Type::SN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2200, 2},  // ac_out_voltage
    {0x2205, Type::SN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2205, 4},  // ac_out_apparent_power
    {0xEB4E, Type::SN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EB4E, 2},  // inv_loop_get_iinv
    {0xED8D, Type::SN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_ED8D, 2},  // dc_channel1_voltage
    {0x0230, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_0230, 2},  // ac_out_voltage_setpoint
    {0x0231, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0231, 2},  // ac_out_voltage_setpoint_min
    {0x0232, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0232, 2},  // ac_out_voltage_setpoint_max
    {0x2206, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_2206, 2},  // ac_load_sense_power_threshold
    {0x2207, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_2207, 2},  // ac_load_sense_power_clear
    {0xEB03, Type::UN8, ACCESS_RW, false, false, true, true, 0, 1, false, 0, INIT_EB03, 1},  // inv_wave_set50hz_not60hz
    {0xEB04, Type::SN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EB04, 2},  // inv_oper_eco_mode_inv_min
    {0xEB06, Type::UN8, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EB06, 1},  // inv_oper_eco_mode_retry_time
    {0xEB10, Type::UN8, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EB10, 1},  // inv_oper_eco_load_detect_periods
    {0x2210, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_2210, 2},  // shutdown_low_voltage_set
    {0x0320, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_0320, 2},  // alarm_low_voltage_set
    {0x0321, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_0321, 2},  // alarm_low_voltage_clear
    {0x2211, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2211, 2},  // voltage_range_min
    {0x2212, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_2212, 2},  // voltage_range_max
    {0xEBBA, Type::UN8, ACCESS_RW, false, false, true, true, 0, 1, false, 0, INIT_EBBA, 1},  // inv_prot_ubat_dyn_cutoff_enable
    {0xEBB7, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EBB7, 2},  // inv_prot_ubat_dyn_cutoff_factor
    {0xEBB5, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EBB5, 2},  // inv_prot_ubat_dyn_cutoff_factor2000
    {0xEBB3, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EBB3, 2},  // inv_prot_ubat_dyn_cutoff_factor250
    {0xEBB2, Type::UN16, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_EBB2, 2},  // inv_prot_ubat_dyn_cutoff_factor5
    {0xEBB1, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EBB1, 2},  // inv_prot_ubat_dyn_cutoff_voltage
    {0x034E, Type::UN8, ACCESS_RW, false, false, true, true, 0, 1, false, 0, INIT_034E, 1},  // relay_control
    {0x034F, Type::UN8, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_034F, 1},  // relay_mode
};

static const TextField BLOCK_0[] = {{"AC_OUT_I", "50"}, {"AC_OUT_V", "23000"}, {"AR", "1"}, {"CS", "9"}, {"FW", "1.19"}, {"MODE", "2"}, {"PID", "0xA201"}, {"SER#", "HQ141112345"}, {"WARN", "1"}};
static const TextBlock BLOCKS[] = {{BLOCK_0, 9}};

}  // namespace vedirect_emu::profile_phoenix_inverter

namespace vedirect_emu {

static const ProfileDef PROFILE_PHOENIX_INVERTER = {
    "Phoenix Inverter 12V 250VA 230Vac",
    0xA201,
    0x119,
    false,
    2000,
    3000,
    0,
    120000,
    profile_phoenix_inverter::BLOCKS,
    1,
    profile_phoenix_inverter::REGS,
    48,
};

}  // namespace vedirect_emu
