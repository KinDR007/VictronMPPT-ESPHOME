#include "victron_select.h"
#include "../victron.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"

#include <cinttypes>

namespace esphome::victron {

// Fallback for ESPHome < 2026.10.0
#ifndef ESPHOME_LOG_TAG
#define ESPHOME_LOG_TAG(name, tag) static const char *const name = tag
#endif

ESPHOME_LOG_TAG(TAG, "victron.select");

void HexSelect::control(const std::string &value) {
  auto index = this->index_of(value);
  if (!index.has_value() || *index >= this->values_.size())
    return;
  if (this->mask_ == -1) {
    this->parent_->write_register(this->register_, this->type_, this->values_[*index], this->nvm_);
    return;
  }
  // Reserved bits stay as the device reports them, so they must be known
  if (!this->has_value_ || this->is_raw_not_available()) {
    ESP_LOGW(TAG, "Register 0x%04X has no value, bits cannot be changed", this->register_);
    return;
  }
  const int64_t kept = this->raw_ & ~this->mask_;
  this->parent_->write_register(this->register_, this->type_, kept | this->values_[*index], this->nvm_);
}

void HexSelect::publish_value() {
  for (size_t i = 0; i < this->values_.size(); i++) {
    if (this->values_[i] != (this->raw_ & this->mask_))
      continue;
#if ESPHOME_VERSION_CODE >= VERSION_CODE(2025, 11, 0)
    // By index, so at() does not copy the label on every poll, Async message and Set echo (#283).
    // ESPHome itself still copies it in publish_state(size_t) for the callback up to 2025.12
    // and for the deprecated `state` member up to 2026.6; from 2026.7.0 on no copy is left.
    if (i < this->size()) {
      this->publish_state(i);
      return;
    }
#else
    // Older versions have no publish by index; publish_state copies the label anyway
    const auto option = this->at(i);
    if (option.has_value()) {
      this->publish_state(*option);
      return;
    }
#endif
  }
  ESP_LOGW(TAG, "Register 0x%04X: value %" PRId64 " is not one of the options", this->register_, this->raw_);
}

}  // namespace esphome::victron
