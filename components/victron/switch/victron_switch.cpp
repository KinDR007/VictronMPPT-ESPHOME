#include "victron_switch.h"
#include "../victron.h"
#include "esphome/core/log.h"

namespace esphome::victron {

// Fallback for ESPHome < 2026.10.0
#ifndef ESPHOME_LOG_TAG
#define ESPHOME_LOG_TAG(name, tag) static const char *const name = tag
#endif

ESPHOME_LOG_TAG(TAG, "victron.switch");

void HexSwitch::write_state(bool state) {
  // The state is published when the device echoes the new value
  if (this->bitmask_ == 0) {
    this->parent_->write_register(this->register_, this->type_, state ? this->on_value_ : this->off_value_, this->nvm_);
    return;
  }
  if (!this->has_value_) {
    ESP_LOGW(TAG, "Register 0x%04X not read yet, bits cannot be changed", this->register_);
    return;
  }
  // From the newest value, including writes still queued (another switch of the same register)
  const int64_t current = this->parent_->expected_raw(this->register_, this->raw_);
  const int64_t value = state ? (current | this->bitmask_) : (current & ~static_cast<int64_t>(this->bitmask_));
  this->parent_->write_register(this->register_, this->type_, value, this->nvm_);
}

void HexSwitch::publish_value() {
  if (this->bitmask_ != 0) {
    this->publish_state((this->raw_ & this->bitmask_) == this->bitmask_);
    return;
  }
  this->publish_state(this->raw_ == this->on_value_);
}

}  // namespace esphome::victron
