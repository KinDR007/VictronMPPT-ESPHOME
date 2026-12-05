#pragma once

#include "esphome/components/button/button.h"
#include "../hex_register.h"

namespace esphome::victron {

class HexButton final : public button::Button, public HexBinding {
 public:
  void set_value(int64_t value) { this->value_ = value; }

 protected:
  void press_action() override;
  void publish_value() override {}
  int64_t value_{0};
};

}  // namespace esphome::victron
