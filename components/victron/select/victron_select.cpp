#include "victron_select.h"
#include "../victron.h"
#include "esphome/core/log.h"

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
  // Reserved bits stay as the device reports them
  const int64_t kept = this->has_value_ ? this->raw_ & ~this->mask_ : 0;
  this->parent_->write_register(this->register_, this->type_, kept | this->values_[*index], this->nvm_);
}

void HexSelect::publish_value() {
  for (size_t i = 0; i < this->values_.size(); i++) {
    if (this->values_[i] != (this->raw_ & this->mask_))
      continue;
    const auto option = this->at(i);
    if (option.has_value()) {
      this->publish_state(*option);
      return;
    }
  }
  ESP_LOGW(TAG, "Register 0x%04X: value %" PRId64 " is not one of the options", this->register_, this->raw_);
}

}  // namespace esphome::victron
