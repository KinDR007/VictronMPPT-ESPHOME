#pragma once

#include <vector>
#include "esphome/components/select/select.h"
#include "../hex_register.h"

namespace esphome::victron {

class HexSelect final : public select::Select, public HexBinding {
 public:
  // Raw values in the order of the select options
  void set_values(std::vector<int64_t> values) { this->values_ = std::move(values); }

 protected:
  void control(const std::string &value) override;
  void publish_value() override;
  std::vector<int64_t> values_;
};

}  // namespace esphome::victron
