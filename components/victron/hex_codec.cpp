#include "hex_codec.h"

#include <cstdio>

namespace esphome::victron::hex {

static constexpr const char *HEX_DIGITS = "0123456789ABCDEF";

static int nibble(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  return -1;
}

uint8_t checksum(uint8_t command, const uint8_t *payload, size_t length) {
  uint8_t check = 0x55 - command;
  for (size_t i = 0; i < length; i++)
    check -= payload[i];
  return check;
}

size_t encode(FrameBuffer &out, uint8_t command, const uint8_t *payload, size_t length) {
  if (length > MAX_PAYLOAD)
    length = MAX_PAYLOAD;
  size_t pos = 0;
  auto append = [&out, &pos](uint8_t byte) {
    out[pos++] = HEX_DIGITS[byte >> 4];
    out[pos++] = HEX_DIGITS[byte & 0x0F];
  };
  out[pos++] = ':';
  out[pos++] = HEX_DIGITS[command & 0x0F];
  for (size_t i = 0; i < length; i++)
    append(payload[i]);
  append(checksum(command, payload, length));
  out[pos++] = '\n';
  out[pos] = '\0';
  return pos;
}

size_t encode_set(FrameBuffer &out, uint16_t id, const uint8_t *value, size_t length) {
  std::array<uint8_t, MAX_PAYLOAD> payload{};
  if (length > MAX_PAYLOAD - 3)
    length = MAX_PAYLOAD - 3;
  payload[0] = id & 0xFF;
  payload[1] = id >> 8;
  for (size_t i = 0; i < length; i++)
    payload[3 + i] = value[i];
  return encode(out, CMD_SET, payload.data(), 3 + length);
}

std::string encode(uint8_t command, const uint8_t *payload, size_t length) {
  FrameBuffer out;
  return std::string(out.data(), encode(out, command, payload, length));
}

std::string encode_get(uint16_t id) {
  const uint8_t payload[3] = {static_cast<uint8_t>(id & 0xFF), static_cast<uint8_t>(id >> 8), 0};
  return encode(CMD_GET, payload, sizeof(payload));
}

std::string encode_set(uint16_t id, const uint8_t *value, size_t length) {
  FrameBuffer out;
  return std::string(out.data(), encode_set(out, id, value, length));
}

DecodeError decode(const char *text, size_t length, Frame &frame) {
  while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r'))
    length--;
  if (length == 0 || text[0] != ':')
    return DecodeError::NO_START;
  // ':', command nibble, checksum byte
  if (length < 4)
    return DecodeError::TOO_SHORT;
  if (length > MAX_FRAME_LENGTH)
    return DecodeError::TOO_LONG;
  if ((length - 2) % 2 != 0)
    return DecodeError::ODD_LENGTH;
  const int command = nibble(text[1]);
  if (command < 0)
    return DecodeError::BAD_CHARACTER;

  // Payload bytes followed by the checksum byte
  const size_t bytes = (length - 2) / 2;
  uint8_t sum = command;
  frame.command = command;
  frame.length = bytes - 1;
  for (size_t i = 0; i < bytes; i++) {
    const int high = nibble(text[2 + 2 * i]);
    const int low = nibble(text[3 + 2 * i]);
    if (high < 0 || low < 0)
      return DecodeError::BAD_CHARACTER;
    const uint8_t byte = (high << 4) | low;
    sum += byte;
    if (i + 1 < bytes)
      frame.payload[i] = byte;
  }
  return sum == 0x55 ? DecodeError::NONE : DecodeError::BAD_CHECKSUM;
}

const char *decode_error_text(DecodeError error) {
  switch (error) {
    case DecodeError::NONE:
      return "ok";
    case DecodeError::NO_START:
      return "missing ':'";
    case DecodeError::TOO_SHORT:
      return "too short";
    case DecodeError::TOO_LONG:
      return "too long";
    case DecodeError::BAD_CHARACTER:
      return "invalid character";
    case DecodeError::ODD_LENGTH:
      return "odd number of hex digits";
    case DecodeError::BAD_CHECKSUM:
      return "checksum mismatch";
  }
  return "unknown";
}

size_t type_size(Type type) {
  switch (type) {
    case Type::UN8:
    case Type::SN8:
      return 1;
    case Type::UN16:
    case Type::SN16:
      return 2;
    case Type::UN24:
      return 3;
    case Type::UN32:
    case Type::SN32:
      return 4;
    case Type::STRING:
      return 0;
  }
  return 0;
}

static bool is_signed(Type type) { return type == Type::SN8 || type == Type::SN16 || type == Type::SN32; }

bool decode_int(Type type, const uint8_t *data, size_t length, int64_t &value) {
  const size_t size = type_size(type);
  if (size == 0 || length != size)
    return false;
  uint64_t raw = 0;
  for (size_t i = 0; i < size; i++)
    raw |= static_cast<uint64_t>(data[i]) << (8 * i);
  if (is_signed(type) && (raw & (1ULL << (8 * size - 1))))
    raw |= ~0ULL << (8 * size);
  value = static_cast<int64_t>(raw);
  return true;
}

size_t encode_int(Type type, int64_t value, uint8_t *out) {
  const size_t size = type_size(type);
  if (size == 0)
    return 0;
  const unsigned bits = 8 * size;
  const int64_t low = is_signed(type) ? -(1LL << (bits - 1)) : 0;
  const int64_t high = is_signed(type) ? (1LL << (bits - 1)) - 1 : (1LL << bits) - 1;
  if (value < low || value > high)
    return 0;
  const auto raw = static_cast<uint64_t>(value);
  for (size_t i = 0; i < size; i++)
    out[i] = (raw >> (8 * i)) & 0xFF;
  return size;
}

bool is_not_available(Type type, int64_t value) {
  switch (type) {
    case Type::UN16:
      return value == 0xFFFF;
    case Type::SN16:
      return value == 0x7FFF;
    case Type::UN32:
      return value == 0xFFFFFFFF;
    case Type::SN32:
      return value == 0x7FFFFFFF;
    default:
      return false;
  }
}

std::string format_version(uint16_t version) {
  // Bits 15..14 are the firmware type, the rest is the version read as hex
  char buffer[16];
  if ((version >> 14) == 0x3) {
    // Release candidate: the highest nibble is the candidate, e.g. 0xD101 = 1.01 candidate D
    snprintf(buffer, sizeof(buffer), "%X.%02X-rc-%X", (version >> 8) & 0x0F, version & 0xFF, version >> 12);
  } else {
    snprintf(buffer, sizeof(buffer), "%X.%02X", (version >> 8) & 0x3F, version & 0xFF);
  }
  return buffer;
}

std::string format_version_24bit(uint32_t version) {
  char buffer[24];
  const uint8_t release = version & 0xFF;
  if (release == 0xFF) {
    snprintf(buffer, sizeof(buffer), "%02X.%02X-official", (version >> 16) & 0xFF, (version >> 8) & 0xFF);
  } else {
    snprintf(buffer, sizeof(buffer), "%02X.%02X-beta-%02X", (version >> 16) & 0xFF, (version >> 8) & 0xFF, release);
  }
  return buffer;
}

}  // namespace esphome::victron::hex
