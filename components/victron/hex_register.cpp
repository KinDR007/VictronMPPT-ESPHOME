#include "hex_register.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"

#include <cinttypes>
#include <cstring>

namespace esphome::victron {

// Fallback for ESPHome < 2026.10.0
#ifndef ESPHOME_LOG_TAG
#define ESPHOME_LOG_TAG(name, tag) static const char *const name = tag
#endif

ESPHOME_LOG_TAG(TAG, "victron.hex");

void HexBinding::handle_value(const uint8_t *data, size_t length) {
  if (!this->supported_)
    return;
  if (this->type_ == hex::Type::STRING) {
    // Zero ended when shorter than the register: the text ends at the first NUL
    const void *end = memchr(data, 0, length);
    if (end != nullptr)
      length = static_cast<const uint8_t *>(end) - data;
    this->text_.assign(reinterpret_cast<const char *>(data), length);
  } else if (!hex::decode_int(this->type_, data, length, this->raw_)) {
    ESP_LOGW(TAG, "Register 0x%04X: %u bytes do not match the configured type", this->register_,
             static_cast<unsigned>(length));
    return;
  }
  this->has_value_ = true;
  this->publish_value();
}

void HexBinding::handle_rejected() {
  if (this->has_value_)
    this->publish_value();
}

void HexBinding::handle_unsupported() {
  if (!this->supported_)
    return;
  ESP_LOGW(TAG, "Register 0x%04X is not supported by the device, polling stopped", this->register_);
  this->supported_ = false;
  this->publish_unavailable();
}

void HexSensor::publish_value() {
  if (this->type_ == hex::Type::STRING || this->is_raw_not_available()) {
    this->publish_state(NAN);
    return;
  }
  this->publish_state(static_cast<float>(this->raw_) * this->scale_ + this->offset_);
}

void HexTextSensor::publish_value() {
  if (this->type_ == hex::Type::STRING) {
    this->publish_state(this->text_);
    return;
  }
  const int64_t value = this->raw_ & this->mask_;
  for (const auto &[raw, label] : this->options_) {
    if (raw == value) {
      this->publish_state(label);
      return;
    }
  }
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%" PRId64, value);
  this->publish_state(buffer);
}

void HexBinding::handle_offline() {
  if (!this->has_value_)
    return;
  this->has_value_ = false;
  this->publish_unavailable();
}

void HexBinarySensor::publish_unavailable() {
#if ESPHOME_VERSION_CODE >= VERSION_CODE(2025, 7, 0)
  this->invalidate_state();
#endif
}

void HexBinarySensor::publish_value() {
  const auto raw = static_cast<uint64_t>(this->raw_);
  this->publish_state(this->bitmask_ == 0 ? raw != 0 : (raw & this->bitmask_) != 0);
}

}  // namespace esphome::victron
