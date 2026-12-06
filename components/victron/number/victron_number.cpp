#include "victron_number.h"
#include "../victron.h"

#include <cmath>

namespace esphome::victron {

void HexNumber::control(float value) {
  // The state is published when the device echoes the new value
  // double and llround: un32 values above 2^31 and 2^24 stay exact (long is 32-bit on the ESP)
  const double raw = (static_cast<double>(value) - this->offset_) / this->scale_;
  this->parent_->write_register(this->register_, this->type_, std::llround(raw), this->nvm_);
}

void HexNumber::publish_value() {
  if (hex::is_not_available(this->type_, this->raw_)) {
    this->publish_state(NAN);
    return;
  }
  this->publish_state(static_cast<float>(this->raw_) * this->scale_ + this->offset_);
}

}  // namespace esphome::victron
