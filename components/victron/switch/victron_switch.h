#pragma once

#include "esphome/components/switch/switch.h"
#include "../hex_register.h"

namespace esphome::victron {

class HexSwitch final : public switch_::Switch, public HexBinding {
 public:
  void set_on_value(int64_t value) { this->on_value_ = value; }
  void set_off_value(int64_t value) { this->off_value_ = value; }
  // Non-zero: the switch sets and clears these bits, the others are kept
  void set_bitmask(uint32_t bitmask) { this->bitmask_ = bitmask; }

 protected:
  void write_state(bool state) override;
  void publish_value() override;
  int64_t on_value_{1};
  int64_t off_value_{0};
  uint32_t bitmask_{0};
};

}  // namespace esphome::victron
