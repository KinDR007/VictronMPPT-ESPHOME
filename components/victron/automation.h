#pragma once

#include <string>
#include <vector>
#include "esphome/core/automation.h"
#include "esphome/core/helpers.h"
#include "esphome/core/version.h"
#include "victron.h"

namespace esphome::victron {

// Actions take their arguments by const reference since ESPHome 2025.11.0
#if ESPHOME_VERSION_CODE >= VERSION_CODE(2025, 11, 0)
#define VICTRON_ACTION_PLAY_ARGS const Ts &...x
#else
#define VICTRON_ACTION_PLAY_ARGS Ts... x
#endif

template<typename... Ts> class SetRegisterAction : public Action<Ts...>, public Parented<VictronComponent> {
 public:
  TEMPLATABLE_VALUE(int64_t, value)
  void set_register(uint16_t id) { this->register_ = id; }
  void set_type(hex::Type type) { this->type_ = type; }
  void set_nvm(bool nvm) { this->nvm_ = nvm; }

  void play(VICTRON_ACTION_PLAY_ARGS) override {
    this->parent_->write_register(this->register_, this->type_, this->value_.value(x...), this->nvm_);
  }

 protected:
  uint16_t register_{0};
  hex::Type type_{hex::Type::UN16};
  bool nvm_{true};
};

template<typename... Ts> class GetRegisterAction : public Action<Ts...>, public Parented<VictronComponent> {
 public:
  void set_register(uint16_t id) { this->register_ = id; }

  void play(VICTRON_ACTION_PLAY_ARGS) override { this->parent_->read_register(this->register_); }

 protected:
  uint16_t register_{0};
};

class HexFrameTrigger : public Trigger<std::string> {
 public:
  explicit HexFrameTrigger(VictronComponent *parent) {
    parent->add_on_hex_frame_callback([this](const std::string &frame) { this->trigger(frame); });
  }
};

class AsyncTrigger : public Trigger<uint16_t, std::vector<uint8_t>> {
 public:
  explicit AsyncTrigger(VictronComponent *parent) {
    parent->add_on_async_callback(
        [this](uint16_t register_id, const std::vector<uint8_t> &value) { this->trigger(register_id, value); });
  }
};

}  // namespace esphome::victron
