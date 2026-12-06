// Golden vectors of the Victron HEX documents, the same as tests/hex/test_protocol.py.
#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>
#include "esphome/components/victron/hex_codec.h"

namespace esphome::victron::hex::testing {

static std::string strip(const std::string &frame) { return frame.substr(0, frame.size() - 1); }

static Frame decoded(const std::string &text) {
  Frame frame;
  EXPECT_EQ(decode(text.data(), text.size(), frame), DecodeError::NONE) << text;
  return frame;
}

static std::vector<uint8_t> payload(const Frame &frame) {
  return {frame.payload.begin(), frame.payload.begin() + frame.length};
}

struct Vector {
  const char *text;
  uint8_t command;
  std::vector<uint8_t> payload;
};

TEST(VictronHexCodecTest, GoldenFramesDecode) {
  const std::vector<Vector> vectors = {
      {":154", CMD_PING, {}},
      {":51641F9", RSP_PING, {0x16, 0x41}},
      {":352", CMD_APP_VERSION, {}},
      {":11641FD", RSP_DONE, {0x16, 0x41}},
      {":451", CMD_PRODUCT_ID, {}},
      {":1000351", RSP_DONE, {0x00, 0x03}},
      {":64F", CMD_RESTART, {}},
      {":7F0ED0071", CMD_GET, {0xF0, 0xED, 0x00}},
      {":7F0ED009600DB", CMD_GET, {0xF0, 0xED, 0x00, 0x96, 0x00}},
      {":8F0ED0064000C", CMD_SET, {0xF0, 0xED, 0x00, 0x64, 0x00}},
      {":253", 0x2, {}},
      {":3020050", RSP_UNKNOWN, {0x02, 0x00}},
      {":4AAAAFD", RSP_ERROR, {0xAA, 0xAA}},
      {":A0102000543", CMD_ASYNC, {0x01, 0x02, 0x00, 0x05}},
      {":70010003E", CMD_GET, {0x00, 0x10, 0x00}},
      {":7001000C80076", CMD_GET, {0x00, 0x10, 0x00, 0xC8, 0x00}},
      {":7FF0F0040", CMD_GET, {0xFF, 0x0F, 0x00}},
  };
  for (const auto &v : vectors) {
    const Frame frame = decoded(v.text);
    EXPECT_EQ(frame.command, v.command) << v.text;
    EXPECT_EQ(payload(frame), v.payload) << v.text;
    // Re-encoding gives the document frame
    EXPECT_EQ(strip(encode(frame.command, frame.payload.data(), frame.length)), v.text);
  }
}

TEST(VictronHexCodecTest, Builders) {
  EXPECT_EQ(encode(CMD_PING), ":154\n");
  EXPECT_EQ(encode(CMD_PRODUCT_ID), ":451\n");
  EXPECT_EQ(encode_get(0xEDF0), ":7F0ED0071\n");
  EXPECT_EQ(encode_get(0x0FFF), ":7FF0F0040\n");
  const uint8_t value[2] = {0x64, 0x00};
  EXPECT_EQ(encode_set(0xEDF0, value, sizeof(value)), ":8F0ED0064000C\n");
}

TEST(VictronHexCodecTest, RegisterAccessors) {
  const Frame frame = decoded(":7F0ED009600DB");
  ASSERT_TRUE(frame.has_register());
  EXPECT_EQ(frame.register_id(), 0xEDF0);
  EXPECT_EQ(frame.flags(), 0);
  ASSERT_EQ(frame.value_length(), 2u);
  EXPECT_EQ(frame.value()[0], 0x96);

  EXPECT_EQ(decoded(":51641F9").word(), 0x4116);
  EXPECT_EQ(decoded(":4AAAAFD").word(), FRAME_ERROR);
  EXPECT_FALSE(decoded(":51641F9").has_register());
}

TEST(VictronHexCodecTest, AcceptsLowerCaseAndTerminators) {
  for (const char *text : {":7f0ed0071", ":7F0ED0071\n", ":7f0ed0071\r\n"}) {
    const Frame frame = decoded(text);
    EXPECT_EQ(frame.register_id(), 0xEDF0) << text;
  }
}

TEST(VictronHexCodecTest, RejectsInvalidFrames) {
  const std::vector<std::pair<const char *, DecodeError>> cases = {
      {"", DecodeError::NO_START},
      {"154", DecodeError::NO_START},
      {":", DecodeError::TOO_SHORT},
      {":1", DecodeError::TOO_SHORT},
      {":15", DecodeError::TOO_SHORT},
      {":1544", DecodeError::ODD_LENGTH},
      {":15G", DecodeError::BAD_CHARACTER},
      {":15G4", DecodeError::ODD_LENGTH},
      {":1 54", DecodeError::ODD_LENGTH},
      {":7F0ED00 71", DecodeError::ODD_LENGTH},
      {":7F0ED00 071", DecodeError::BAD_CHARACTER},
      {":G54", DecodeError::BAD_CHARACTER},
      {":452", DecodeError::BAD_CHECKSUM},
      {":7F0ED0072", DecodeError::BAD_CHECKSUM},
  };
  for (const auto &[text, error] : cases) {
    Frame frame;
    EXPECT_EQ(decode(text, strlen(text), frame), error) << '"' << text << '"';
  }
  const std::string longest = encode(CMD_SET, std::vector<uint8_t>(MAX_PAYLOAD, 0).data(), MAX_PAYLOAD);
  Frame frame;
  EXPECT_EQ(decode(longest.data(), longest.size(), frame), DecodeError::NONE);
  EXPECT_EQ(frame.length, MAX_PAYLOAD);
  const std::string too_long = ":8" + std::string(2 * (MAX_PAYLOAD + 1), '0') + "00";
  EXPECT_EQ(decode(too_long.data(), too_long.size(), frame), DecodeError::TOO_LONG);
}

TEST(VictronHexCodecTest, IntegerTypes) {
  int64_t value = 0;
  const uint8_t un16[2] = {0x96, 0x00};
  ASSERT_TRUE(decode_int(Type::UN16, un16, 2, value));
  EXPECT_EQ(value, 150);
  const uint8_t sn16[2] = {0x9C, 0xFF};
  ASSERT_TRUE(decode_int(Type::SN16, sn16, 2, value));
  EXPECT_EQ(value, -100);
  const uint8_t sn32[4] = {0x18, 0xFC, 0xFF, 0xFF};
  ASSERT_TRUE(decode_int(Type::SN32, sn32, 4, value));
  EXPECT_EQ(value, -1000);
  const uint8_t un24[3] = {0xFF, 0x12, 0x01};
  ASSERT_TRUE(decode_int(Type::UN24, un24, 3, value));
  EXPECT_EQ(value, 0x0112FF);
  const uint8_t un32[4] = {0xFF, 0xFF, 0xFF, 0xFF};
  ASSERT_TRUE(decode_int(Type::UN32, un32, 4, value));
  EXPECT_EQ(value, 0xFFFFFFFF);
  EXPECT_FALSE(decode_int(Type::UN16, un16, 1, value));
  EXPECT_FALSE(decode_int(Type::STRING, un16, 2, value));

  uint8_t out[4] = {};
  EXPECT_EQ(encode_int(Type::UN16, 100, out), 2u);
  EXPECT_EQ(out[0], 0x64);
  EXPECT_EQ(out[1], 0x00);
  EXPECT_EQ(encode_int(Type::SN16, -100, out), 2u);
  EXPECT_EQ(out[0], 0x9C);
  EXPECT_EQ(out[1], 0xFF);
  EXPECT_EQ(encode_int(Type::UN8, 256, out), 0u);
  EXPECT_EQ(encode_int(Type::UN8, -1, out), 0u);
  EXPECT_EQ(encode_int(Type::SN8, -128, out), 1u);
  EXPECT_EQ(encode_int(Type::SN8, 128, out), 0u);
  EXPECT_EQ(encode_int(Type::UN32, 0xFFFFFFFF, out), 4u);
  EXPECT_EQ(encode_int(Type::STRING, 1, out), 0u);
}

TEST(VictronHexCodecTest, NotAvailableMarkers) {
  EXPECT_TRUE(is_not_available(Type::UN16, 0xFFFF));
  EXPECT_TRUE(is_not_available(Type::SN16, 0x7FFF));
  EXPECT_TRUE(is_not_available(Type::SN32, 0x7FFFFFFF));
  EXPECT_TRUE(is_not_available(Type::UN32, 0xFFFFFFFF));
  EXPECT_FALSE(is_not_available(Type::UN16, 0xFFFE));
  EXPECT_FALSE(is_not_available(Type::UN8, 0xFF));
}

TEST(VictronHexCodecTest, Versions) {
  EXPECT_EQ(format_version(0x4116), "1.16");
  EXPECT_EQ(format_version(0x0156), "1.56");
  EXPECT_EQ(format_version(0x4165), "1.65");
  EXPECT_EQ(format_version_24bit(0x0112FF), "01.12-official");
  EXPECT_EQ(format_version_24bit(0x011205), "01.12-beta-05");
}

// #290: release candidate D of version 1.01 (BlueSolar HEX document)
TEST(VictronHexCodecTest, ReleaseCandidateVersion) { EXPECT_EQ(format_version(0xD101), "1.01-rc-D"); }

}  // namespace esphome::victron::hex::testing
