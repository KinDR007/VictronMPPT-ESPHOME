#pragma once

// VE.Direct HEX-mode frame codec, free of ESPHome dependencies.
// Mirrors tools/vedirect_hex/protocol.py.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace esphome::victron::hex {

// Host -> device
enum Command : uint8_t {
  CMD_ENTER_BOOT = 0x0,
  CMD_PING = 0x1,
  CMD_APP_VERSION = 0x3,
  CMD_PRODUCT_ID = 0x4,
  CMD_RESTART = 0x6,
  CMD_GET = 0x7,
  CMD_SET = 0x8,
  CMD_ASYNC = 0xA,
};

// Device -> host
enum Response : uint8_t {
  RSP_DONE = 0x1,
  // Frame error, the payload is 0xAAAA like a frame error sent with RSP_ERROR
  RSP_CHECKSUM = 0x2,
  RSP_UNKNOWN = 0x3,
  RSP_ERROR = 0x4,
  RSP_PING = 0x5,
  RSP_GET = 0x7,
  RSP_SET = 0x8,
  RSP_ASYNC = 0xA,
};

// Flags of Get / Set / Async responses
enum Flags : uint8_t {
  FLAG_UNKNOWN_ID = 0x01,
  FLAG_NOT_SUPPORTED = 0x02,
  FLAG_PARAMETER_ERROR = 0x04,
};

static constexpr size_t MAX_PAYLOAD = 255;
// ':', command, payload and checksum as hex characters
static constexpr size_t MAX_FRAME_LENGTH = 2 + 2 * MAX_PAYLOAD + 2;
// Error response word for a frame with a wrong checksum or format
static constexpr uint16_t FRAME_ERROR = 0xAAAA;
// Ping answer of products with 24-bit versions (Orion XS): 0xYFFF
static constexpr uint16_t PING_NO_VERSION = 0x0FFF;
// Register holding the 24-bit version of these products
static constexpr uint16_t REG_FIRMWARE_24BIT = 0x0102;

struct Frame {
  uint8_t command{0};
  uint8_t length{0};
  std::array<uint8_t, MAX_PAYLOAD> payload{};

  // Get, Set and Async frames carry id (2 bytes LE), flags and value
  bool has_register() const {
    return (this->command == CMD_GET || this->command == CMD_SET || this->command == CMD_ASYNC) && this->length >= 3;
  }
  uint16_t register_id() const { return this->payload[0] | (this->payload[1] << 8); }
  uint8_t flags() const { return this->payload[2]; }
  const uint8_t *value() const { return this->payload.data() + 3; }
  size_t value_length() const { return this->length >= 3 ? this->length - 3 : 0; }
  // Little endian word at the start of the payload (Ping, Done, Unknown, Error)
  uint16_t word() const { return this->length >= 2 ? this->payload[0] | (this->payload[1] << 8) : 0; }
};

enum class DecodeError : uint8_t { NONE, NO_START, TOO_SHORT, TOO_LONG, BAD_CHARACTER, ODD_LENGTH, BAD_CHECKSUM };

uint8_t checksum(uint8_t command, const uint8_t *payload, size_t length);

// Buffer for a complete frame including '\n' and a terminating NUL
using FrameBuffer = std::array<char, MAX_FRAME_LENGTH + 2>;

// Writes the complete frame including ':' and '\n' (NUL terminated), returns its length
size_t encode(FrameBuffer &out, uint8_t command, const uint8_t *payload = nullptr, size_t length = 0);
size_t encode_set(FrameBuffer &out, uint16_t id, const uint8_t *value, size_t length);
// Allocating variants for tests and logs
std::string encode(uint8_t command, const uint8_t *payload = nullptr, size_t length = 0);
std::string encode_get(uint16_t id);
std::string encode_set(uint16_t id, const uint8_t *value, size_t length);

// Accepts upper and lower case hex and an optional "\r\n" or "\n" terminator
DecodeError decode(const char *text, size_t length, Frame &frame);
const char *decode_error_text(DecodeError error);

enum class Type : uint8_t { UN8, SN8, UN16, SN16, UN24, UN32, SN32, STRING };

// Size in bytes, 0 for STRING
size_t type_size(Type type);
// Fails when the length does not match the type
bool decode_int(Type type, const uint8_t *data, size_t length, int64_t &value);
// Returns the number of bytes written, 0 when the value does not fit the type
size_t encode_int(Type type, int64_t value, uint8_t *out);
// "Not available" markers of the Victron documents
bool is_not_available(Type type, int64_t value);

// 16-bit version word as the Text-mode field FW shows it: 0x4116 -> "1.16"
std::string format_version(uint16_t version);
// 24-bit version 0xHHMMLL as the Text-mode field FWE: 0x0112FF -> "01.12-official"
std::string format_version_24bit(uint32_t version);

}  // namespace esphome::victron::hex
