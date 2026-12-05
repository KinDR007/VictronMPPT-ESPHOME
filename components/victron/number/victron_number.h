#pragma once

#include "esphome/components/number/number.h"
#include "../hex_register.h"

namespace esphome::victron {

class HexNumber final : public number::Number, public HexBinding {
 public:
  void set_scale(float scale) { this->scale_ = scale; }

 protected:
  void control(float value) override;
  void publish_value() override;
  void publish_unavailable() override { this->publish_state(NAN); }
  float scale_{1.0f};
};

}  // namespace esphome::victron
