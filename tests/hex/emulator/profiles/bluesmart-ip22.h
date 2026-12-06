#pragma once
// Generated from tools/vedirect_hex/profiles/bluesmart-ip22.yaml
// by `python -m tools.vedirect_hex gen-emulator`. Do not edit.
#include "hex_emulator.h"

namespace vedirect_emu::profile_bluesmart_ip22 {

static const uint8_t INIT_0100[] = {0x00, 0x32, 0xA3, 0xFF};
static const uint8_t INIT_0102[] = {0x00, 0xFF, 0x42, 0x03};
static const uint8_t INIT_010A[] = {0x48, 0x51, 0x32, 0x32, 0x34, 0x39, 0x54, 0x4E, 0x46, 0x56, 0x4D};
static const uint8_t INIT_010B[] = {0x42, 0x6C, 0x75, 0x65, 0x20, 0x53, 0x6D, 0x61, 0x72, 0x74, 0x20, 0x49, 0x50, 0x32, 0x32, 0x20, 0x43, 0x68, 0x61, 0x72, 0x67, 0x65, 0x72, 0x20, 0x32, 0x34, 0x7C, 0x38};
static const uint8_t INIT_0120[] = {0x77, 0x00, 0x00, 0x00};
static const uint8_t INIT_0200[] = {0x01};
static const uint8_t INIT_0201[] = {0x03};
static const uint8_t INIT_2009[] = {0x00};
static const uint8_t INIT_EDDA[] = {0x00};
static const uint8_t INIT_200E[] = {0x21};
static const uint8_t INIT_EDD5[] = {0x7F, 0x0A};
static const uint8_t INIT_ED8D[] = {0x7F, 0x0A};
static const uint8_t INIT_EDD7[] = {0x14, 0x00};
static const uint8_t INIT_ED8F[] = {0x14, 0x00};
static const uint8_t INIT_EDDF[] = {0x50, 0x00};
static const uint8_t INIT_EDF1[] = {0xFF};
static const uint8_t INIT_EDF7[] = {0x40, 0x0B};
static const uint8_t INIT_EDF6[] = {0xC8, 0x0A};
static const uint8_t INIT_EDF5[] = {0x50, 0x0A};
static const uint8_t INIT_EDF0[] = {0x50, 0x00};
static const uint8_t INIT_EDEF[] = {0x18};

static const RegDef REGS[] = {
    {0x0100, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0100, 4},  // product_id
    {0x0102, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0102, 4},  // firmware_version
    {0x010A, Type::STRING, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_010A, 11},  // serial_number
    {0x010B, Type::STRING, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_010B, 28},  // model_name
    {0x0120, Type::UN32, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0120, 4},  // device_uptime
    {0x0200, Type::UN8, ACCESS_RW, false, false, false, false, 0, 0, false, 0, INIT_0200, 1},  // device_mode
    {0x0201, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_0201, 1},  // device_state
    {0x2009, Type::UN8, ACCESS_R, false, true, false, false, 0, 0, false, 0, INIT_2009, 1},  // error_code
    {0xEDDA, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EDDA, 1},  // charger_error_code
    {0x200E, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_200E, 1},  // network_mode
    {0xEDD5, Type::UN16, ACCESS_R, false, true, false, false, 0, 0, false, 0, INIT_EDD5, 2},  // charger_voltage
    {0xED8D, Type::SN16, ACCESS_R, false, true, false, false, 0, 0, false, 0, INIT_ED8D, 2},  // battery_voltage
    {0xEDD7, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EDD7, 2},  // charger_current
    {0xED8F, Type::SN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_ED8F, 2},  // battery_current
    {0xEDDF, Type::UN16, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EDDF, 2},  // charger_maximum_current
    {0xEDF1, Type::UN8, ACCESS_RW, true, false, false, false, 0, 0, false, 0, INIT_EDF1, 1},  // battery_type
    {0xEDF7, Type::UN16, ACCESS_RW, true, false, true, true, 1600, 3480, false, 0, INIT_EDF7, 2},  // battery_absorption_voltage
    {0xEDF6, Type::UN16, ACCESS_RW, true, false, true, true, 1600, 3480, false, 0, INIT_EDF6, 2},  // battery_float_voltage
    {0xEDF5, Type::UN16, ACCESS_RW, true, false, true, true, 1600, 3480, false, 0, INIT_EDF5, 2},  // battery_storage_voltage
    {0xEDF0, Type::UN16, ACCESS_RW, true, false, true, true, 0, 80, false, 0, INIT_EDF0, 2},  // battery_maximum_current
    {0xEDEF, Type::UN8, ACCESS_R, false, false, false, false, 0, 0, false, 0, INIT_EDEF, 1},  // battery_voltage_nominal
};

static const TextField BLOCK_0[] = {{"PID", "0xA332"}, {"FWE", "0342FF"}, {"SER#", "HQ2249TNFVM"}, {"V", "26870"}, {"I", "2000"}, {"T", "---"}, {"ERR", "0"}, {"CS", "3"}, {"HC#", "57825"}};
static const TextBlock BLOCKS[] = {{BLOCK_0, 9}};

}  // namespace vedirect_emu::profile_bluesmart_ip22

namespace vedirect_emu {

static const ProfileDef PROFILE_BLUESMART_IP22 = {
    "Blue Smart IP22 Charger 24|8",
    0xA332,
    0x342FF,
    true,
    0,
    3000,
    3000,
    120000,
    profile_bluesmart_ip22::BLOCKS,
    1,
    profile_bluesmart_ip22::REGS,
    21,
};

}  // namespace vedirect_emu
