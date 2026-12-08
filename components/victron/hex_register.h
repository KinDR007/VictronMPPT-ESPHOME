#pragma once

// Entities bound to a VE.Direct HEX register. The hub polls the register and
// passes every Get / Set / Async value of it to the bindings.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "hex_codec.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome::victron {

class VictronComponent;

// update_interval of a binding: 0 = the hub's hex update_interval
static constexpr uint32_t HEX_INTERVAL_DEFAULT = 0;
// update_interval "never": only Async messages and Set echoes update the value
static constexpr uint32_t HEX_INTERVAL_NEVER = UINT32_MAX;

class HexBinding {
 public:
  virtual ~HexBinding() = default;

  void set_parent(VictronComponent *parent) { this->parent_ = parent; }
  void set_register(uint16_t id) { this->register_ = id; }
  void set_type(hex::Type type) { this->type_ = type; }
  void set_update_interval(uint32_t interval) { this->update_interval_ = interval; }
  void set_nvm(bool nvm) { this->nvm_ = nvm; }
  // The reserved "not available" raw value (0xFFFF, ...) is a real value of the register
  void set_available_all(bool available_all) { this->available_all_ = available_all; }

  uint16_t get_register() const { return this->register_; }
  hex::Type get_type() const { return this->type_; }
  uint32_t get_update_interval() const { return this->update_interval_; }
  bool is_nvm() const { return this->nvm_; }
  // The register reports "not available" (all bits set), unless every value is valid for it
  bool is_raw_not_available() const { return !this->available_all_ && hex::is_not_available(this->type_, this->raw_); }
  bool is_supported() const { return this->supported_; }
  bool has_value() const { return this->has_value_; }
  int64_t get_raw() const { return this->raw_; }

  // Value of a Get or Set response or an Async message without error flags
  void handle_value(const uint8_t *data, size_t length);
  // A Set was rejected or not sent: show the last known value again
  void handle_rejected();
  // The device does not know or support the register (flag 0x01 or 0x02)
  void handle_unsupported();
  // The device stopped answering: the value is unknown until the next answer
  void handle_offline();

  // Polling state, owned by the hub
  uint32_t last_poll{0};
  bool polled{false};

 protected:
  virtual void publish_value() = 0;
  virtual void publish_unavailable() {}

  VictronComponent *parent_{nullptr};
  uint16_t register_{0};
  hex::Type type_{hex::Type::UN16};
  uint32_t update_interval_{HEX_INTERVAL_DEFAULT};
  bool nvm_{false};
  bool available_all_{false};
  bool supported_{true};
  bool has_value_{false};
  int64_t raw_{0};
  std::string text_;
};

class HexSensor final : public sensor::Sensor, public HexBinding {
 public:
  void set_scale(float scale) { this->scale_ = scale; }
  // physical = raw * scale + offset, e.g. Kelvin registers shown in degrees Celsius
  void set_offset(float offset) { this->offset_ = offset; }

 protected:
  void publish_value() override;
  void publish_unavailable() override { this->publish_state(NAN); }
  float scale_{1.0f};
  float offset_{0.0f};
};

class HexTextSensor final : public text_sensor::TextSensor, public HexBinding {
 public:
  void add_option(int64_t raw, const std::string &label) { this->options_.emplace_back(raw, label); }
  // Bits of the register that carry the option, the other bits are ignored
  void set_mask(uint32_t mask) { this->mask_ = mask; }

 protected:
  void publish_value() override;
  std::vector<std::pair<int64_t, std::string>> options_;
  int64_t mask_{-1};
};

class HexBinarySensor final : public binary_sensor::BinarySensor, public HexBinding {
 public:
  void set_bitmask(uint32_t bitmask) { this->bitmask_ = bitmask; }

 protected:
  void publish_value() override;
  void publish_unavailable() override;
  // 0: any non-zero value is "on"
  uint32_t bitmask_{0};
};

}  // namespace esphome::victron
