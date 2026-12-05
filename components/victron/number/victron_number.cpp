#include "victron_number.h"
#include "../victron.h"

#include <cmath>

namespace esphome::victron {

void HexNumber::control(float value) {
  // The state is published when the device echoes the new value
  this->parent_->write_register(this->register_, this->type_, std::lround((value - this->offset_) / this->scale_),
                                this->nvm_);
}

void HexNumber::publish_value() {
  if (hex::is_not_available(this->type_, this->raw_)) {
    this->publish_state(NAN);
    return;
  }
  this->publish_state(static_cast<float>(this->raw_) * this->scale_ + this->offset_);
}

}  // namespace esphome::victron
