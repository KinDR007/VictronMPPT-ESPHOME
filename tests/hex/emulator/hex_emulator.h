#pragma once
// Device side of VE.Direct (Text-mode blocks plus HEX-mode commands) for the
// ESPHome HEX emulators in tests/hex/. Portable C++17 without ESPHome
// dependencies, so the host test can compile it. Mirrors
// tools/vedirect_hex/simulator.py; tests/hex/test_emulator_parity.py checks
// that both produce identical bytes.

#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace vedirect_emu {

enum class Type : uint8_t { UN8, SN8, UN16, SN16, UN24, UN32, SN32, STRING, BYTES };
enum Access : uint8_t { ACCESS_R = 1, ACCESS_W = 2, ACCESS_RW = 3 };

struct RegDef {
  uint16_t id;
  Type type;
  uint8_t access;
  bool nvm;
  bool async;
  bool has_min;
  bool has_max;
  int64_t min;
  int64_t max;
  bool has_also;
  int64_t also;
  const uint8_t *init;
  uint8_t init_len;
};

struct TextField {
  const char *label;
  const char *value;
};

struct TextBlock {
  const TextField *fields;
  uint8_t count;
};

struct ProfileDef {
  const char *name;
  uint16_t product_id;
  uint32_t firmware;
  bool text_always;
  uint32_t text_suspend_ms;
  uint32_t text_period_ms;
  uint32_t async_ms;
  uint32_t async_window_ms;
  const TextBlock *blocks;
  uint8_t block_count;
  const RegDef *regs;
  uint16_t reg_count;
};

enum Command : uint8_t { CMD_ENTER_BOOT = 0x0, CMD_PING = 0x1, CMD_APP_VERSION = 0x3, CMD_PRODUCT_ID = 0x4,
                         CMD_RESTART = 0x6, CMD_GET = 0x7, CMD_SET = 0x8, CMD_ASYNC = 0xA };
enum Response : uint8_t { RSP_DONE = 0x1, RSP_UNKNOWN = 0x3, RSP_ERROR = 0x4, RSP_PING = 0x5 };
enum Flags : uint8_t { FLAG_UNKNOWN_ID = 0x01, FLAG_NOT_SUPPORTED = 0x02, FLAG_PARAMETER_ERROR = 0x04 };

static constexpr size_t MAX_LINE = 2 * 255 + 4;
static constexpr uint16_t PING_NO_VERSION = 0x7FFF;

inline int type_size(Type type) {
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
    default:
      return -1;  // variable length
  }
}

inline bool type_signed(Type type) { return type == Type::SN8 || type == Type::SN16 || type == Type::SN32; }

inline int64_t decode_int(Type type, const uint8_t *data, size_t len) {
  uint64_t raw = 0;
  for (size_t i = 0; i < len; i++)
    raw |= static_cast<uint64_t>(data[i]) << (8 * i);
  if (type_signed(type) && len > 0 && (data[len - 1] & 0x80))
    raw |= ~uint64_t{0} << (8 * len);
  return static_cast<int64_t>(raw);
}

inline void encode_frame(std::string &out, uint8_t command, const uint8_t *payload, size_t len) {
  static const char HEX_DIGITS[] = "0123456789ABCDEF";
  uint8_t check = 0x55 - command;
  out.push_back(':');
  out.push_back(HEX_DIGITS[command & 0x0F]);
  for (size_t i = 0; i < len; i++) {
    out.push_back(HEX_DIGITS[payload[i] >> 4]);
    out.push_back(HEX_DIGITS[payload[i] & 0x0F]);
    check -= payload[i];
  }
  out.push_back(HEX_DIGITS[check >> 4]);
  out.push_back(HEX_DIGITS[check & 0x0F]);
  out.push_back('\n');
}

inline void encode_text_block(std::string &out, const TextBlock &block) {
  const size_t start = out.size();
  for (uint8_t i = 0; i < block.count; i++) {
    out += "\r\n";
    out += block.fields[i].label;
    out += '\t';
    out += block.fields[i].value;
  }
  out += "\r\nChecksum\t";
  uint8_t sum = 0;
  for (size_t i = start; i < out.size(); i++)
    sum += static_cast<uint8_t>(out[i]);
  out.push_back(static_cast<char>(static_cast<uint8_t>(0x100 - sum)));
}

class HexDevice {
 public:
  using Writer = std::function<void(const uint8_t *data, size_t len)>;
  // Called for every HEX frame: direction ">>" received, "<<" sent
  using FrameLogger = std::function<void(const char *direction, const std::string &frame)>;

  HexDevice(const ProfileDef &profile, Writer writer) : profile_(profile), writer_(std::move(writer)) {
    this->values_.resize(profile.reg_count);
    this->reset();
  }

  void set_frame_logger(FrameLogger logger) { this->logger_ = std::move(logger); }
  const ProfileDef &profile() const { return this->profile_; }
  uint32_t nvm_writes() const { return this->nvm_writes_; }

  // Power-up state: volatile registers back to profile values
  void reset() {
    for (uint16_t i = 0; i < this->profile_.reg_count; i++) {
      const RegDef &reg = this->profile_.regs[i];
      if (!reg.nvm || !this->initialised_)
        this->values_[i].assign(reg.init, reg.init + reg.init_len);
    }
    this->initialised_ = true;
    this->hex_seen_ = false;
    this->next_text_ms_ = this->now_;
  }

  void receive(uint8_t c, uint32_t now) {
    this->now_ = now;
    if (c == ':') {
      this->line_.assign(1, ':');
      this->in_frame_ = true;
    } else if (!this->in_frame_) {
      return;  // anything outside a HEX frame is ignored
    } else if (c == '\n') {
      this->in_frame_ = false;
      this->handle_line_();
    } else if (c != '\r') {
      this->line_.push_back(static_cast<char>(c));
      if (this->line_.size() > MAX_LINE) {
        this->in_frame_ = false;
        this->reply_frame_error_();
      }
    }
  }

  // Sends due text blocks, periodic async messages and pending responses
  void loop(uint32_t now) {
    this->now_ = now;
    std::string out;
    if (static_cast<int32_t>(now - this->next_text_ms_) >= 0) {
      this->next_text_ms_ = now + this->profile_.text_period_ms;
      if (!this->text_suspended_()) {
        for (uint8_t i = 0; i < this->profile_.block_count; i++)
          encode_text_block(out, this->profile_.blocks[i]);
      }
    }
    if (this->profile_.async_ms != 0 && this->hex_active_() && static_cast<int32_t>(now - this->next_async_ms_) >= 0) {
      this->next_async_ms_ = now + this->profile_.async_ms;
      for (uint16_t i = 0; i < this->profile_.reg_count; i++) {
        if (this->profile_.regs[i].async)
          this->queue_register_(CMD_ASYNC, i);
      }
    }
    out += this->pending_;
    this->pending_.clear();
    if (!out.empty())
      this->writer_(reinterpret_cast<const uint8_t *>(out.data()), out.size());
  }

  // Device side change, e.g. from a Home Assistant action. Returns false for
  // an unknown register or a value of the wrong size.
  bool update(uint16_t id, const uint8_t *data, size_t len, uint32_t now) {
    this->now_ = now;
    const int index = this->find_(id);
    if (index < 0)
      return false;
    const RegDef &reg = this->profile_.regs[index];
    const int size = type_size(reg.type);
    if (size >= 0 && static_cast<size_t>(size) != len)
      return false;
    std::vector<uint8_t> value(data, data + len);
    const bool changed = value != this->values_[index];
    this->values_[index] = std::move(value);
    if (changed && reg.async && this->hex_active_())
      this->queue_register_(CMD_ASYNC, index);
    return true;
  }

  bool update_int(uint16_t id, int64_t raw, uint32_t now) {
    const int index = this->find_(id);
    if (index < 0)
      return false;
    const int size = type_size(this->profile_.regs[index].type);
    if (size < 0)
      return false;
    uint8_t data[4];
    for (int i = 0; i < size; i++)
      data[i] = static_cast<uint8_t>(static_cast<uint64_t>(raw) >> (8 * i));
    return this->update(id, data, size, now);
  }

  const std::vector<uint8_t> *value(uint16_t id) const {
    const int index = this->find_(id);
    return index < 0 ? nullptr : &this->values_[index];
  }

 protected:
  int find_(uint16_t id) const {
    for (uint16_t i = 0; i < this->profile_.reg_count; i++) {
      if (this->profile_.regs[i].id == id)
        return i;
    }
    return -1;
  }

  bool hex_active_() const {
    return this->hex_seen_ && this->now_ - this->last_hex_ms_ < this->profile_.async_window_ms;
  }

  bool text_suspended_() const {
    return !this->profile_.text_always && this->hex_seen_ &&
           this->now_ - this->last_hex_ms_ < this->profile_.text_suspend_ms;
  }

  static int nibble_(char c) {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    return -1;
  }

  void handle_line_() {
    if (this->logger_)
      this->logger_(">>", this->line_);
    // ':' + command nibble + payload byte pairs + checksum pair
    const size_t body = this->line_.size() - 1;
    if (body < 3 || body % 2 == 0) {
      this->reply_frame_error_();
      return;
    }
    const int command = nibble_(this->line_[1]);
    std::vector<uint8_t> bytes;
    bytes.reserve(body / 2);
    for (size_t i = 2; i + 1 < this->line_.size(); i += 2) {
      const int high = nibble_(this->line_[i]);
      const int low = nibble_(this->line_[i + 1]);
      if (command < 0 || high < 0 || low < 0) {
        this->reply_frame_error_();
        return;
      }
      bytes.push_back(static_cast<uint8_t>(high << 4 | low));
    }
    uint8_t sum = static_cast<uint8_t>(command);
    for (uint8_t b : bytes)
      sum += b;
    if (sum != 0x55) {
      this->reply_frame_error_();
      return;
    }
    bytes.pop_back();  // checksum
    this->last_hex_ms_ = this->now_;
    this->hex_seen_ = true;
    this->handle_command_(static_cast<uint8_t>(command), bytes);
  }

  void handle_command_(uint8_t command, const std::vector<uint8_t> &payload) {
    const bool wide = this->profile_.firmware > 0xFFFF;
    const uint16_t version = wide ? PING_NO_VERSION : static_cast<uint16_t>(0x4000 | (this->profile_.firmware & 0x0FFF));
    const uint8_t version_le[2] = {static_cast<uint8_t>(version), static_cast<uint8_t>(version >> 8)};
    switch (command) {
      case CMD_PING:
        this->queue_frame_(RSP_PING, version_le, 2);
        return;
      case CMD_APP_VERSION:
        if (wide)
          break;  // deprecated on 24-bit version products: answered as unknown
        this->queue_frame_(RSP_DONE, version_le, 2);
        return;
      case CMD_PRODUCT_ID: {
        const uint8_t pid[2] = {static_cast<uint8_t>(this->profile_.product_id),
                                static_cast<uint8_t>(this->profile_.product_id >> 8)};
        this->queue_frame_(RSP_DONE, pid, 2);
        return;
      }
      case CMD_RESTART:
        this->reset();
        return;
      case CMD_ENTER_BOOT: {
        const uint8_t zero[2] = {0, 0};
        this->queue_frame_(RSP_ERROR, zero, 2);
        return;
      }
      case CMD_GET:
        this->handle_get_(payload);
        return;
      case CMD_SET:
        this->handle_set_(payload);
        return;
      default:
        break;
    }
    const uint8_t unknown[2] = {command, 0};
    this->queue_frame_(RSP_UNKNOWN, unknown, 2);
  }

  void handle_get_(const std::vector<uint8_t> &payload) {
    if (payload.size() != 3) {
      this->reply_frame_error_();
      return;
    }
    const uint16_t id = payload[0] | payload[1] << 8;
    const int index = this->find_(id);
    if (index < 0) {
      this->queue_flags_(CMD_GET, id, FLAG_UNKNOWN_ID);
      return;
    }
    this->queue_register_(CMD_GET, index);
  }

  void handle_set_(const std::vector<uint8_t> &payload) {
    if (payload.size() < 3) {
      this->reply_frame_error_();
      return;
    }
    const uint16_t id = payload[0] | payload[1] << 8;
    const int index = this->find_(id);
    if (index < 0) {
      this->queue_flags_(CMD_SET, id, FLAG_UNKNOWN_ID);
      return;
    }
    const RegDef &reg = this->profile_.regs[index];
    if (!(reg.access & ACCESS_W)) {
      this->queue_flags_(CMD_SET, id, FLAG_NOT_SUPPORTED);
      return;
    }
    const uint8_t *value = payload.data() + 3;
    const size_t len = payload.size() - 3;
    const int size = type_size(reg.type);
    if (size >= 0) {
      if (static_cast<size_t>(size) != len) {
        this->queue_flags_(CMD_SET, id, FLAG_PARAMETER_ERROR);
        return;
      }
      const int64_t raw = decode_int(reg.type, value, len);
      const bool also = reg.has_also && raw == reg.also;
      if (!also && ((reg.has_min && raw < reg.min) || (reg.has_max && raw > reg.max))) {
        this->queue_flags_(CMD_SET, id, FLAG_PARAMETER_ERROR);
        return;
      }
    }
    this->values_[index].assign(value, value + len);
    if (reg.nvm)
      this->nvm_writes_++;
    this->queue_register_(CMD_SET, index);
  }

  void reply_frame_error_() {
    const uint8_t payload[2] = {0xAA, 0xAA};
    this->queue_frame_(RSP_ERROR, payload, 2);
  }

  void queue_flags_(uint8_t command, uint16_t id, uint8_t flags) {
    const uint8_t payload[3] = {static_cast<uint8_t>(id), static_cast<uint8_t>(id >> 8), flags};
    this->queue_frame_(command, payload, 3);
  }

  void queue_register_(uint8_t command, int index) {
    const uint16_t id = this->profile_.regs[index].id;
    std::vector<uint8_t> payload = {static_cast<uint8_t>(id), static_cast<uint8_t>(id >> 8), 0};
    payload.insert(payload.end(), this->values_[index].begin(), this->values_[index].end());
    this->queue_frame_(command, payload.data(), payload.size());
  }

  void queue_frame_(uint8_t command, const uint8_t *payload, size_t len) {
    const size_t start = this->pending_.size();
    encode_frame(this->pending_, command, payload, len);
    if (this->logger_) {
      std::string frame = this->pending_.substr(start);
      frame.pop_back();  // '\n'
      this->logger_("<<", frame);
    }
  }

  const ProfileDef &profile_;
  Writer writer_;
  FrameLogger logger_;
  std::vector<std::vector<uint8_t>> values_;
  std::string line_;
  std::string pending_;
  bool in_frame_{false};
  bool initialised_{false};
  bool hex_seen_{false};
  uint32_t last_hex_ms_{0};
  uint32_t next_text_ms_{0};
  uint32_t next_async_ms_{0};
  uint32_t now_{0};
  uint32_t nvm_writes_{0};
};

// Single emulator instance shared by the lambdas of an ESPHome configuration
inline HexDevice *&instance() {
  static HexDevice *device = nullptr;
  return device;
}

}  // namespace vedirect_emu
