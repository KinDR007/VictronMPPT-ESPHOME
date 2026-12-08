#include "victron.h"
#include "esphome/core/log.h"
#include <algorithm>  // std::min, std::max_element
#include <cctype>
#include <cinttypes>
#include "esphome/core/helpers.h"

// Fallback for ESPHome < 2026.10.0
#ifndef ESPHOME_LOG_TAG
#define ESPHOME_LOG_TAG(name, tag) static const char *const name = tag
#endif
// Fallback for older ESPHome versions
#ifndef LOG_STR_LITERAL
#define LOG_STR_LITERAL(s) (s)
#endif

namespace esphome::victron {

ESPHOME_LOG_TAG(TAG, "victron");

// Max. UART bytes per loop() call to avoid starving other components
static constexpr size_t MAX_BYTES_PER_LOOP = 128;
// Longest HEX frame: ':', command, 255 payload bytes and checksum as hex
static constexpr uint16_t MAX_HEX_FRAME_LENGTH = hex::MAX_FRAME_LENGTH;
// VE.Direct labels have up to 9 characters, values up to 33: longer fields are noise
static constexpr size_t MAX_LABEL_LENGTH = 32;
static constexpr size_t MAX_VALUE_LENGTH = 64;
// Startup (ping, product id) is retried at this interval while the device is offline
static constexpr uint32_t HEX_START_RETRY_MS = 10000;
// Consecutive request failures that mark the device offline
static constexpr uint8_t HEX_MAX_FAILURES = 3;
// Tags of the startup requests
static constexpr uint8_t HEX_TAG_START = 1;
static constexpr uint8_t HEX_TAG_FIRMWARE_24BIT = 2;
static constexpr uint8_t HEX_TAG_PRODUCT_ID = 3;

static const char *device_type_text(int value);

static constexpr uint8_t OFF_REASONS_SIZE = 16;
static constexpr const char *OFF_REASONS[OFF_REASONS_SIZE] = {
    "No input power",                       // 0000 0000 0000 0001
    "Switched off (power switch)",          // 0000 0000 0000 0010
    "Switched off (device mode register)",  // 0000 0000 0000 0100
    "Remote input",                         // 0000 0000 0000 1000
    "Protection active",                    // 0000 0000 0001 0000
    "Paygo",                                // 0000 0000 0010 0000
    "BMS",                                  // 0000 0000 0100 0000
    "Engine shutdown detection",            // 0000 0000 1000 0000
    "Analysing input voltage",              // 0000 0001 0000 0000
    "Unknown: Bit 10",                      // 0000 0010 0000 0000
    "Unknown: Bit 11",                      // 0000 0100 0000 0000
    "Unknown: Bit 12",                      // 0000 1000 0000 0000
    "Unknown: Bit 13",                      // 0001 0000 0000 0000
    "Unknown: Bit 14",                      // 0010 0000 0000 0000
    "Unknown: Bit 15",                      // 0100 0000 0000 0000
    "Unknown: Bit 16",                      // 1000 0000 0000 0000
};

void VictronComponent::dump_config() {  // NOLINT(google-readability-function-size,readability-function-size)
  // The effective interval, rounded to whole block periods
  const uint32_t periods = (this->throttle_threshold_ + BLOCK_PERIOD_MS / 2) / BLOCK_PERIOD_MS;
  ESP_LOGCONFIG(TAG,
                "Victron:\n"
                "  Throttle: %" PRIu32 " ms (effective: %" PRIu32 " ms per block type)\n"
                "  Validate checksum: %s\n"
                "  Data timeout: %" PRIu32 " ms",
                this->throttle_, std::max<uint32_t>(periods, 1) * BLOCK_PERIOD_MS, YESNO(this->validate_checksum_),
                this->data_timeout_);
  if (this->hex_mode_) {
    ESP_LOGCONFIG(TAG,
                  "  Protocol: HEX\n"
                  "    Update interval: %" PRIu32 " ms\n"
                  "    Keepalive: %" PRIu32 " ms\n"
                  "    Min. write interval (NVM): %" PRIu32 " ms\n"
                  "    Register entities: %u",
                  this->hex_update_interval_, this->hex_keepalive_, this->hex_min_write_interval_,
                  static_cast<unsigned>(this->hex_bindings_.size()));
  }
  LOG_BINARY_SENSOR("  ", "Load state", load_state_binary_sensor_);
  LOG_BINARY_SENSOR("  ", "Relay state", relay_state_binary_sensor_);
  LOG_SENSOR("  ", "Max Power Yesterday", max_power_yesterday_sensor_);
  LOG_SENSOR("  ", "Max Power Today", max_power_today_sensor_);
  LOG_SENSOR("  ", "Yield Total", yield_total_sensor_);
  LOG_SENSOR("  ", "Yield Yesterday", yield_yesterday_sensor_);
  LOG_SENSOR("  ", "Yield Today", yield_today_sensor_);
  LOG_SENSOR("  ", "Panel Voltage", panel_voltage_sensor_);
  LOG_SENSOR("  ", "Panel Power", panel_power_sensor_);
  LOG_SENSOR("  ", "Battery Voltage", battery_voltage_sensor_);
  LOG_SENSOR("  ", "Battery Voltage 2", battery_voltage_2_sensor_);
  LOG_SENSOR("  ", "Battery Voltage 3", battery_voltage_3_sensor_);
  LOG_SENSOR("  ", "Battery Current", battery_current_sensor_);
  LOG_SENSOR("  ", "Battery Current", battery_current_2_sensor_);
  LOG_SENSOR("  ", "Battery Current", battery_current_3_sensor_);
  LOG_SENSOR("  ", "AC Out Voltage", ac_out_voltage_sensor_);
  LOG_SENSOR("  ", "AC Out Current", ac_out_current_sensor_);
  LOG_SENSOR("  ", "Load Current", load_current_sensor_);
  LOG_SENSOR("  ", "Day Number", day_number_sensor_);
  LOG_SENSOR("  ", "Charging Mode ID", charging_mode_id_sensor_);
  LOG_SENSOR("  ", "Error Code", error_code_sensor_);
  LOG_SENSOR("  ", "Warning Code", warning_code_sensor_);
  LOG_SENSOR("  ", "Tracking Mode ID", tracking_mode_id_sensor_);
  LOG_SENSOR("  ", "Device Mode ID", device_mode_id_sensor_);
  LOG_SENSOR("  ", "Off Reason Bitmask", off_reason_bitmask_sensor_);
  LOG_TEXT_SENSOR("  ", "Charging Mode", charging_mode_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Error Text", error_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Warning Text", warning_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Tracking Mode", tracking_mode_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Device Mode", device_mode_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Firmware Version", firmware_version_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Firmware Version 24bit", firmware_version_24bit_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Device Type", device_type_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Off Reason", off_reason_text_sensor_);

  LOG_SENSOR("  ", "Battery Temperature ", battery_temperature_sensor_);
  LOG_SENSOR("  ", "Instantaneous Power", instantaneous_power_sensor_);
  LOG_SENSOR("  ", "Consumed Amp Hours", consumed_amp_hours_sensor_);
  LOG_SENSOR("  ", "State Of Charge", state_of_charge_sensor_);
  LOG_SENSOR("  ", "Time To Go", time_to_go_sensor_);
  LOG_SENSOR("  ", "Depth Of The Deepest Discharge", depth_of_the_deepest_discharge_sensor_);
  LOG_SENSOR("  ", "Depth Of The Last Discharge", depth_of_the_last_discharge_sensor_);
  LOG_SENSOR("  ", "Number Of Charge Cycles", number_of_charge_cycles_sensor_);
  LOG_SENSOR("  ", "Number Of Full Discharges", number_of_full_discharges_sensor_);
  LOG_SENSOR("  ", "Min Battery Voltage", min_battery_voltage_sensor_);
  LOG_SENSOR("  ", "Max Battery Voltage", max_battery_voltage_sensor_);
  LOG_SENSOR("  ", "Last Full Charge", last_full_charge_sensor_);
  LOG_SENSOR("  ", "Amount Of Discharged Energy", amount_of_discharged_energy_sensor_);
  LOG_SENSOR("  ", "Amount Of Charged Energy", amount_of_charged_energy_sensor_);
  LOG_TEXT_SENSOR("  ", "Alarm Condition Active", alarm_condition_active_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Alarm Reason", alarm_reason_text_sensor_);
  LOG_TEXT_SENSOR("  ", "Model Description", model_description_text_sensor_);
}

void VictronComponent::commit_staged_() {
  for (const auto &item : this->staged_numerics_) {
    item.sensor->publish_state(item.value);
  }
  for (const auto &item : this->staged_binaries_) {
    item.sensor->publish_state(item.state);
  }
  for (const auto &item : this->staged_texts_) {
    item.sensor->publish_state(item.state);
  }
  this->clear_staged_();
}

void VictronComponent::start_block_(uint32_t now) {
  // Devices with many fields (e.g. BMV-70x/712, SmartShunt) split their data
  // into several blocks, each with its own checksum and sent at its own time.
  // The throttle applies per block type, identified by the first label.
  this->in_block_ = true;
  this->block_start_ = now;
  this->block_type_ = fnv1_hash(this->label_);

  this->block_throttle_ = this->find_block_throttle_(this->block_type_);
  this->publish_block_ =
      this->block_throttle_ == nullptr || now - this->block_throttle_->last_publish >= this->throttle_threshold_;

  // Without checksum validation values are published while they arrive
  if (this->publish_block_ && !this->validate_checksum_) {
    this->mark_published_();
  }
}

VictronComponent::BlockThrottle *VictronComponent::find_block_throttle_(uint32_t block_type) {
  for (auto &entry : this->block_throttles_) {
    if (entry.used && entry.block_type == block_type)
      return &entry;
  }
  return nullptr;
}

void VictronComponent::mark_published_() {
  if (this->block_throttle_ == nullptr) {
    // New block type: take a free slot or replace the least recently published
    // type. Partial blocks (e.g. after boot) can register bogus types; they age out.
    auto age = [this](const BlockThrottle &entry) {
      return entry.used ? this->block_start_ - entry.last_publish : UINT32_MAX;
    };
    this->block_throttle_ =
        &*std::max_element(this->block_throttles_.begin(), this->block_throttles_.end(),
                           [&age](const BlockThrottle &a, const BlockThrottle &b) { return age(a) < age(b); });
    this->block_throttle_->used = true;
    this->block_throttle_->block_type = this->block_type_;
  }
  // Use the start of the block to keep the publish interval stable
  this->block_throttle_->last_publish = this->block_start_;
}

void VictronComponent::clear_staged_() {
  this->staged_numerics_.clear();
  this->staged_binaries_.clear();
  this->staged_texts_.clear();
}

void VictronComponent::loop() {
  const uint32_t now = this->get_millis();
  if (this->data_timeout_ > 0 && this->received_block_ && !this->data_timed_out_ &&
      now - this->last_valid_block_ >= this->data_timeout_) {
    // The device stopped sending (switched off, cable removed): do not keep the last values
    ESP_LOGW(TAG, "No valid block for %" PRIu32 " s, sensors set to unknown", this->data_timeout_ / 1000);
    this->data_timed_out_ = true;
    for (auto *sensor : this->timeout_sensors_)
      sensor->publish_state(NAN);
#if ESPHOME_VERSION_CODE >= VERSION_CODE(2025, 7, 0)
    for (auto *sensor : this->timeout_binary_sensors_)
      sensor->invalidate_state();
#endif
  }
  // A pause between two lines counts too, unless a HEX frame was sent during the block: the device
  // may hold its text output while it answers
  const bool hex_sent_in_block = this->hex_mode_ && this->hex_client_.last_send() != 0 &&
                                 static_cast<int32_t>(this->hex_client_.last_send() - this->block_start_) >= 0;
  const bool in_line = state_ > 0 || hex_length_ > 0;
  // Only a real pause counts: bytes that waited in the UART buffer while loop() was blocked are no gap
  if ((in_line || (this->in_block_ && !hex_sent_in_block)) && !available() && (now - last_rx_ >= 200)) {
    // No data in the middle of a block, also between two lines: discard the incomplete block
    ESP_LOGW(TAG, "Discarding incomplete block: no data received for 200 ms");
    state_ = 0;
    hex_length_ = 0;
    checksum_ = 0;
    this->in_block_ = false;
    this->publish_block_ = false;
    this->clear_staged_();
  }

  if (this->hex_mode_)
    this->hex_loop_(now);

  if (!available())
    return;

  last_rx_ = now;
  size_t bytes_read = 0;
  while (available() && bytes_read < MAX_BYTES_PER_LOOP) {
    uint8_t c;
    read_byte(&c);
    bytes_read++;

    // VE.Direct HEX frame (":...\n"), e.g. an asynchronous message. It may
    // interrupt a text block anywhere except the checksum byte, which can be
    // ':' itself. The text block is resumed afterwards and its checksum
    // excludes the HEX bytes.
    if (hex_length_ > 0) {
      if (c == '\n') {
        hex_length_ = 0;
        if (this->collect_hex_frames_)
          this->handle_hex_frame_(now);
      } else if (++hex_length_ > MAX_HEX_FRAME_LENGTH) {
        ESP_LOGW(TAG, "Discarding HEX frame without end");
        hex_length_ = 0;
      } else if (this->collect_hex_frames_) {
        hex_frame_.push_back(c);
      }
      continue;
    }
    if (c == ':' && (state_ != 2 || label_ != "Checksum")) {
      hex_length_ = 1;
      hex_frame_.assign(1, ':');
      continue;
    }

    checksum_ = (checksum_ + c) & 0xff;
    if (state_ == 3) {
      // Rest of an overlong field: skipped until the end of its line
      if (c == '\r' || c == '\n')
        state_ = 0;
      continue;
    }
    if (state_ == 0) {
      if (c == '\r' || c == '\n') {
        continue;
      }
      label_.clear();
      value_.clear();
      state_ = 1;
    }
    if (state_ == 1) {
      if (c == '\t') {
        state_ = 2;
        // The first label of a block identifies its type
        if (!this->in_block_ && label_ != "Checksum") {
          this->start_block_(now);
        }
      } else if (label_.size() < MAX_LABEL_LENGTH) {
        label_.push_back(c);
      } else {
        ESP_LOGV(TAG, "Discarding overlong label");
        state_ = 3;
      }
      continue;
    }
    if (state_ == 2) {
      if (label_ == "Checksum") {
        state_ = 0;
        const bool publish = this->publish_block_;
        this->in_block_ = false;
        this->publish_block_ = false;
        // The checksum is used as end of block indicator.
        // The modulo-256 sum of all bytes in the block should be 0.
        if (!this->validate_checksum_ || checksum_ == 0) {
          // Throttled blocks count as well: the device is still sending
          this->last_valid_block_ = now;
          this->received_block_ = true;
          this->data_timed_out_ = false;
        }
        if (this->validate_checksum_) {
          if (checksum_ != 0) {
            ESP_LOGW(TAG, "Dropping block due to checksum mismatch (calculated %u)", checksum_);
            this->clear_staged_();
          } else if (publish) {
            this->mark_published_();
            this->commit_staged_();
          }
        } else if (checksum_ != 0 && publish) {
          ESP_LOGW(TAG, "Processing block with checksum error. Consider enabling option 'validate_checksum'");
        }
        checksum_ = 0;
        continue;
      }
      if (c == '\r' || c == '\n') {
        // Values of throttled blocks are not even parsed
        if (this->publish_block_) {
          this->handle_value_();
        }
        state_ = 0;
      } else if (value_.size() < MAX_VALUE_LENGTH) {
        value_.push_back(c);
      } else {
        ESP_LOGV(TAG, "Discarding overlong value of %s", label_.c_str());
        state_ = 3;
      }
    }
  }
}

void VictronComponent::setup() {
  if (this->collect_hex_frames_ || this->hex_mode_)
    this->hex_frame_.reserve(MAX_HEX_FRAME_LENGTH);
  if (!this->hex_mode_)
    return;
  this->collect_hex_frames_ = true;
  size_t nvm_bindings = 0;
  for (auto *binding : this->hex_bindings_)
    nvm_bindings += binding->is_nvm() ? 1 : 0;
  this->hex_nvm_last_write_.reserve(nvm_bindings);
  // One entry per register with a queued Set, at most one per queue slot
  this->hex_last_set_.reserve(hex::HexClient::MAX_QUEUE);
  this->hex_client_.set_sender([this](const char *frame, size_t length) {
    ESP_LOGV(TAG, "HEX TX %.*s", static_cast<int>(length - 1), frame);
    this->write_array(reinterpret_cast<const uint8_t *>(frame), length);
  });
  this->hex_client_.set_on_complete([this](const hex::Request &request, const hex::Frame *response) {
    this->handle_hex_complete_(request, response);
  });
}

void VictronComponent::hex_loop_(uint32_t now) {
  if (!this->hex_online_) {
    if (!this->hex_starting_ && (this->hex_last_start_ == 0 || now - this->hex_last_start_ >= HEX_START_RETRY_MS)) {
      this->hex_last_start_ = now == 0 ? 1 : now;
      // Ping first: the answer tells whether the product has 16-bit or 24-bit versions
      this->hex_starting_ = this->hex_client_.request(hex::CMD_PING, 0, nullptr, 0, HEX_TAG_START);
    }
  } else if (this->hex_client_.idle()) {
    // One poll at a time keeps the queue free for writes; round robin over the due bindings
    const size_t count = this->hex_bindings_.size();
    for (size_t i = 0; i < count; i++) {
      const size_t index = (this->hex_poll_index_ + i) % count;
      auto *binding = this->hex_bindings_[index];
      uint32_t interval = binding->get_update_interval();
      if (interval == HEX_INTERVAL_DEFAULT)
        interval = this->hex_update_interval_;
      if (interval == HEX_INTERVAL_NEVER || !binding->is_supported())
        continue;
      if (binding->polled && now - binding->last_poll < interval)
        continue;
      binding->polled = true;
      binding->last_poll = now;
      this->hex_poll_index_ = index + 1;
      this->hex_client_.get(binding->get_register());
      break;
    }
    // Keeps devices with hibernation (Phoenix Inverter) awake
    if (this->hex_client_.idle() && this->hex_keepalive_ > 0 &&
        now - this->hex_client_.last_send() >= this->hex_keepalive_) {
      this->hex_client_.request(hex::CMD_PING);
    }
  }

  this->hex_client_.loop(now);

  if (this->hex_client_.consecutive_failures() >= HEX_MAX_FAILURES)
    this->hex_go_offline_();
}

void VictronComponent::handle_hex_complete_(const hex::Request &request, const hex::Frame *response) {
  switch (request.tag) {
    case HEX_TAG_START: {
      this->hex_starting_ = false;
      if (response == nullptr || response->command != hex::RSP_PING) {
        ESP_LOGD(TAG, "No answer to HEX ping, retrying in %" PRIu32 " s", HEX_START_RETRY_MS / 1000);
        return;
      }
      this->hex_online_ = true;
      const uint16_t version = response->word();
      if ((version & hex::PING_NO_VERSION) == hex::PING_NO_VERSION) {
        this->hex_client_.get(hex::REG_FIRMWARE_24BIT, HEX_TAG_FIRMWARE_24BIT);
      } else {
        const std::string text = hex::format_version(version);
        ESP_LOGI(TAG, "HEX firmware %s", text.c_str());
        auto *sensor = this->firmware_version_text_sensor_;
        if (sensor != nullptr && !sensor->has_state())
          sensor->publish_state(text);
      }
      this->hex_client_.request(hex::CMD_PRODUCT_ID, 0, nullptr, 0, HEX_TAG_PRODUCT_ID);
      return;
    }
    case HEX_TAG_FIRMWARE_24BIT: {
      if (response == nullptr || response->command != hex::RSP_GET || response->flags() != 0)
        return;
      // Identifier byte (0x00), then the version as un24 (Orion XS HEX document, VE.Can register list).
      // Three bytes without identifier are accepted as well.
      const uint8_t *data = response->value();
      size_t length = response->value_length();
      if (length == 4) {
        data++;
        length--;
      }
      int64_t value;
      if (!hex::decode_int(hex::Type::UN24, data, length, value))
        return;
      const std::string text = hex::format_version_24bit(value);
      ESP_LOGI(TAG, "HEX firmware %s", text.c_str());
      auto *sensor = this->firmware_version_24bit_text_sensor_;
      if (sensor != nullptr && !sensor->has_state())
        sensor->publish_state(text);
      return;
    }
    case HEX_TAG_PRODUCT_ID: {
      if (response == nullptr || response->command != hex::RSP_DONE)
        return;
      const char *type = device_type_text(response->word());
      ESP_LOGI(TAG, "HEX product id 0x%04X (%s)", response->word(), type);
      auto *sensor = this->device_type_text_sensor_;
      if (sensor != nullptr && !sensor->has_state())
        sensor->publish_state(type);
      return;
    }
    default:
      // A Set without answer or answered with an error frame (no register, so not dispatched)
      if (request.command == hex::CMD_SET && (response == nullptr || response->command != hex::RSP_SET)) {
        ESP_LOGW(TAG, "Write to register 0x%04X not confirmed", request.id);
        this->set_failed_(request.id);
      }
      return;
  }
}

void VictronComponent::hex_go_offline_() {
  if (this->hex_online_) {
    ESP_LOGW(TAG, "Device does not answer HEX requests, retrying every %" PRIu32 " s", HEX_START_RETRY_MS / 1000);
  }
  const bool was_online = this->hex_online_;
  this->hex_online_ = false;
  this->hex_starting_ = false;
  this->hex_client_.clear();
  this->hex_last_set_.clear();
  for (auto *binding : this->hex_bindings_) {
    binding->polled = false;
    if (was_online)
      binding->handle_offline();
  }
}

void VictronComponent::handle_hex_frame_(uint32_t now) {
  ESP_LOGV(TAG, "HEX RX %s", this->hex_frame_.c_str());
  this->hex_frame_callback_.call(this->hex_frame_);
  hex::Frame frame;
  const hex::DecodeError error = hex::decode(this->hex_frame_.data(), this->hex_frame_.size(), frame);
  if (error != hex::DecodeError::NONE) {
    ESP_LOGD(TAG, "Invalid HEX frame (%s): %s", hex::decode_error_text(error), this->hex_frame_.c_str());
    return;
  }
  this->hex_client_.handle_frame(frame, now);
  if (frame.has_register())
    this->dispatch_register_frame_(frame);
}

void VictronComponent::dispatch_register_frame_(const hex::Frame &frame) {
  const uint16_t id = frame.register_id();
  const uint8_t flags = frame.flags();
  if (flags != 0) {
    ESP_LOGW(TAG, "%s of register 0x%04X failed: flags 0x%02X%s%s%s",
             frame.command == hex::RSP_SET ? LOG_STR_LITERAL("Set") : LOG_STR_LITERAL("Get"), id, flags,
             (flags & hex::FLAG_UNKNOWN_ID) ? LOG_STR_LITERAL(" unknown id") : LOG_STR_LITERAL(""),
             (flags & hex::FLAG_NOT_SUPPORTED) ? LOG_STR_LITERAL(" not supported") : LOG_STR_LITERAL(""),
             (flags & hex::FLAG_PARAMETER_ERROR) ? LOG_STR_LITERAL(" parameter error") : LOG_STR_LITERAL(""));
  } else if (frame.command == hex::RSP_ASYNC && this->async_callback_.size() > 0) {
    // Only with an on_async trigger, in a reused buffer: Async frames arrive all the time
    this->async_value_.assign(frame.value(), frame.value() + frame.value_length());
    this->async_callback_.call(id, this->async_value_);
  }
  if (frame.command == hex::RSP_SET && flags != 0) {
    this->set_failed_(id);
    return;
  }
  for (auto *binding : this->hex_bindings_) {
    if (binding->get_register() != id)
      continue;
    if (flags == 0) {
      binding->handle_value(frame.value(), frame.value_length());
    } else if (frame.command == hex::RSP_GET && (flags & (hex::FLAG_UNKNOWN_ID | hex::FLAG_NOT_SUPPORTED))) {
      binding->handle_unsupported();
    }
  }
  if (frame.command == hex::RSP_SET)
    this->settle_set_(id);
}

void VictronComponent::set_failed_(uint16_t id) {
  // Later Sets of the register started from this one (bits of another switch, duplicate check): drop them
  const size_t dropped = this->hex_client_.cancel(hex::CMD_SET, id);
  if (dropped > 0) {
    ESP_LOGW(TAG, "Dropped %u queued writes to register 0x%04X", static_cast<unsigned>(dropped), id);
  }
  this->settle_set_(id);
  for (auto *binding : this->hex_bindings_) {
    if (binding->get_register() == id)
      binding->handle_rejected();
  }
  // The device may have applied the write and only its answer was lost: read the register again
  this->hex_client_.get(id);
}

int64_t VictronComponent::expected_raw(uint16_t id, int64_t known) const {
  if (!this->hex_client_.has_pending(hex::CMD_SET, id))
    return known;
  for (const auto &entry : this->hex_last_set_) {
    if (entry.first == id)
      return entry.second;
  }
  return known;
}

void VictronComponent::settle_set_(uint16_t id) {
  // Kept while a later Set of the register is still queued: it holds the value of that one
  if (this->hex_client_.has_pending(hex::CMD_SET, id))
    return;
  for (auto it = this->hex_last_set_.begin(); it != this->hex_last_set_.end(); ++it) {
    if (it->first == id) {
      this->hex_last_set_.erase(it);
      return;
    }
  }
}

bool VictronComponent::read_register(uint16_t id) {
  if (!this->hex_mode_) {
    ESP_LOGW(TAG, "Reading register 0x%04X needs protocol: hex", id);
    return false;
  }
  return this->hex_client_.get(id);
}

bool VictronComponent::write_register(uint16_t id, hex::Type type, int64_t value, bool nvm, bool force) {
  auto reject = [this, id]() {
    for (auto *binding : this->hex_bindings_) {
      if (binding->get_register() == id)
        binding->handle_rejected();
    }
    return false;
  };
  if (!this->hex_mode_ || !this->hex_online_) {
    ESP_LOGW(TAG, "Write to register 0x%04X rejected: device offline", id);
    return reject();
  }
  uint8_t data[4];
  const size_t length = hex::encode_int(type, value, data);
  if (length == 0) {
    ESP_LOGW(TAG, "Write to register 0x%04X rejected: %" PRId64 " does not fit the register type", id, value);
    return reject();
  }
  // Skip a write of the value the register already has. Compared with queued Sets as well, so
  // on -> off -> on before the echo is not lost; not for bindings that are never read, their value
  // may be old (e.g. Phoenix settings after a restart without saving)
  for (auto *binding : this->hex_bindings_) {
    if (binding->get_register() != id)
      continue;
    if (!force && binding->has_value() && binding->get_type() == type &&
        binding->get_update_interval() != HEX_INTERVAL_NEVER && this->expected_raw(id, binding->get_raw()) == value) {
      ESP_LOGD(TAG, "Register 0x%04X already has value %" PRId64 ", not written", id, value);
      // While a Set is queued the entity waits for its echo, the last value read is no longer current
      if (!this->hex_client_.has_pending(hex::CMD_SET, id))
        binding->handle_rejected();
      return true;
    }
  }
  const uint32_t now = this->get_millis();
  if (nvm) {
    auto it = std::find_if(this->hex_nvm_last_write_.begin(), this->hex_nvm_last_write_.end(),
                           [id](const std::pair<uint16_t, uint32_t> &entry) { return entry.first == id; });
    if (it != this->hex_nvm_last_write_.end() && now - it->second < this->hex_min_write_interval_) {
      ESP_LOGW(TAG,
               "Write to NVM register 0x%04X rejected: last write %" PRIu32 " s ago, min_write_interval %" PRIu32 " s",
               id, (now - it->second) / 1000, this->hex_min_write_interval_ / 1000);
      return reject();
    }
  }
  if (!this->hex_client_.request(hex::CMD_SET, id, data, length, 0, true)) {
    ESP_LOGW(TAG, "Write to register 0x%04X rejected: request queue full", id);
    return reject();
  }
  bool known = false;
  for (auto &entry : this->hex_last_set_) {
    if (entry.first == id) {
      entry.second = value;
      known = true;
    }
  }
  if (!known)
    this->hex_last_set_.emplace_back(id, value);
  if (nvm) {
    // Counted only once the write is queued: a rejected write does not lock the register
    auto it = std::find_if(this->hex_nvm_last_write_.begin(), this->hex_nvm_last_write_.end(),
                           [id](const std::pair<uint16_t, uint32_t> &entry) { return entry.first == id; });
    if (it == this->hex_nvm_last_write_.end()) {
      this->hex_nvm_last_write_.emplace_back(id, now);
    } else {
      it->second = now;
    }
    this->hex_nvm_writes_++;
    ESP_LOGI(TAG, "Writing NVM register 0x%04X = %" PRId64 " (NVM write #%" PRIu32 " since boot)", id, value,
             this->hex_nvm_writes_);
  } else {
    ESP_LOGD(TAG, "Writing register 0x%04X = %" PRId64, id, value);
  }
  return true;
}

static const char *charging_mode_text(int value) {
  switch (value) {
    case 0:
      return "Off";
    case 1:
      return "Low power";
    case 2:
      return "Fault";
    case 3:
      return "Bulk";
    case 4:
      return "Absorption";
    case 5:
      return "Float";
    case 6:
      return "Storage";
    case 7:
      return "Equalize (manual)";
    case 8:
      return "Passthru";
    case 9:
      return "Inverting";
    case 10:
      return "Assisting";
    case 11:
      return "Power supply";
    case 242:
      return "Reverse charging blocked";
    case 243:
      return "Reverse charging";
    case 244:
      return "Sustain";
    case 245:
      return "Starting-up";
    case 246:
      return "Repeated absorption";
    case 247:
      return "Auto equalize / Recondition";
    case 248:
      return "BatterySafe";
    case 249:
      return "Load detect";
    case 250:
      return "Blocked";
    case 251:
      return "Test";
    case 252:
      return "External control";
    default:
      return "Unknown";
  }
}

// The ERR table of the VE.Direct protocol document lists part of these codes; 22, 23 and 200..215 follow
// https://www.victronenergy.com/live/mppt-error-codes, the other texts the error list of
// node-red-contrib-victron (MIT License, Copyright (c) 2018 Victron Energy BV)
static const char *error_code_text(int value) {
  switch (value) {
    case 0:
      return "No error";
    case 1:
      return "Battery temperature too high";
    case 2:
      return "Battery voltage too high";
    case 3:
      return "Battery temperature sensor miswired (+)";
    case 4:
      return "Battery temperature sensor miswired (-)";
    case 5:
      return "Battery temperature sensor disconnected";
    case 6:
      return "Battery voltage sense miswired (+)";
    case 7:
      return "Battery voltage sense miswired (-)";
    case 8:
      return "Battery voltage sense disconnected";
    case 9:
      return "Battery voltage wire losses too high";
    case 10:
      return "Battery voltage too low";
    case 11:
      return "Battery ripple voltage too high";
    case 12:
      return "Battery low state of charge";
    case 13:
      return "Battery mid-point voltage issue";
    case 14:
      return "Battery temperature too low";
    case 17:
      return "Charger temperature too high";
    case 18:
      return "Charger over current";
    case 19:
      return "Charger current reversed";
    case 20:
      return "Bulk time limit exceeded";
    case 21:
      return "Current sensor issue";
    case 22:
    case 23:
      return "Internal temperature sensor failure";
    case 24:
      return "Charger internal fan not detected";
    case 25:
      return "Charger internal fan over-current";
    case 26:
      return "Terminals overheated";
    case 27:
      return "Charger short circuit";
    case 28:
      return "Converter issue";
    case 29:
      return "Over-charge protection";
    case 31:
      return "Input voltage out of range";
    case 32:
      return "Input voltage too low";
    case 33:
      return "Input voltage too high (solar panel)";
    case 34:
      return "Input current too high (solar panel)";
    case 35:
      return "Input excessive power";
    case 36:
      return "Input polarity issue";
    case 37:
      return "Input voltage absent";
    case 38:
      return "Input shutdown (excessive battery voltage)";
    case 39:
      return "Input shutdown (due to current flow during off mode)";
    case 40:
      return "Internal failure (input failed to shut down)";
    case 41:
      return "Inverter shutdown (panel isolation resistance too low)";
    case 42:
      return "Inverter shutdown (ground current too high)";
    case 43:
      return "Inverter shutdown (voltage over ground relay too high)";
    case 50:
      return "Inverter overload";
    case 51:
      return "Inverter temperature too high";
    case 52:
      return "Inverter excessive current";
    case 53:
      return "Inverter DC level";
    case 54:
      return "Inverter AC level";
    case 55:
      return "Inverter DC fail";
    case 56:
      return "Inverter AC fail";
    case 57:
      return "Inverter AC on output";
    case 58:
      return "Inverter bridge fault";
    case 59:
      return "ACIN1 relay test fault";
    case 60:
      return "ACIN2 relay test fault";
    case 65:
      return "Lost communication with one of devices";
    case 66:
      return "Synchronised charging device configuration issue";
    case 67:
      return "BMS connection lost";
    case 68:
      return "Network misconfigured";
    case 113:
      return "Non-volatile storage write error";
    case 114:
      return "CPU temperature too high";
    case 115:
      return "CAN/SCI communication lost";
    case 116:
      return "Factory calibration data lost";
    case 117:
      return "Invalid/incompatible firmware";
    case 118:
      return "Incompatible hardware";
    case 119:
      return "User settings invalid";
    case 120:
      return "Reference voltage failure";
    case 121:
      return "Tester fail";
    case 122:
      return "Non-volatile history data invalid";
    case 200:
    case 201:
      return "Internal DC voltage error";
    case 202:
      return "Internal GFCI sensor error";
    case 203:
    case 205:
    case 212:
    case 215:
      return "Internal supply voltage error";
    default:
      return "Unknown";
  }
}

// AR (alarm reason) and WARN (warning reason) are bit masks with the same bit
// definition (VE.Direct Text protocol); several reasons can be active at once.
static std::string reason_text(uint32_t mask, const char *none) {
  static const char *const REASONS[] = {
      "Low Voltage",      "High Voltage", "Low SOC",  "Low Starter Voltage", "High Starter Voltage", "Low Temperature",
      "High Temperature", "Mid Voltage",  "Overload", "DC-ripple",           "Low V AC out",         "High V AC out",
      "Short Circuit",    "BMS Lockout",
  };
  if (mask == 0)
    return none;
  std::string text;
  for (size_t bit = 0; bit < sizeof(REASONS) / sizeof(REASONS[0]); bit++) {
    if ((mask & (1UL << bit)) == 0)
      continue;
    if (!text.empty())
      text += ", ";
    text += REASONS[bit];
  }
  const uint32_t unknown = mask & ~((1UL << (sizeof(REASONS) / sizeof(REASONS[0]))) - 1);
  if (unknown != 0) {
    char buf[24];
    snprintf(buf, sizeof(buf), "%sUnknown 0x%" PRIX32, text.empty() ? "" : ", ", unknown);
    text += buf;
  }
  return text;
}

static const char *tracking_mode_text(int value) {
  switch (value) {
    case 0:
      return "Off";
    case 1:
      return "Limited";
    case 2:
      return "Active";
    case 255:
      return "Not available";
    default:
      return "Unknown";
  }
}

static const char *device_mode_text(int value) {
  switch (value) {
    case 0:
      return "Off";
    case 1:
      return "Charger";
    case 2:
      return "On";
    case 4:
      return "Off";
    case 5:
      return "Eco";
    case 253:
      return "Hibernate";
    default:
      return "Unknown";
  }
}

static const char *dc_monitor_mode_text(int value) {
  switch (value) {
    case -9:
      return "Solar charger";
    case -8:
      return "Wind turbine";
    case -7:
      return "Shaft generator";
    case -6:
      return "Alternator";
    case -5:
      return "Fuel cell";
    case -4:
      return "Water generator";
    case -3:
      return "DC/DC charger";
    case -2:
      return "AC charger";
    case -1:
      return "Generic source";
    case 0:
      return "Battery monitor (BMV)";
    case 1:
      return "Generic load";
    case 2:
      return "Electric drive";
    case 3:
      return "Fridge";
    case 4:
      return "Water pump";
    case 5:
      return "Bilge pump";
    case 6:
      return "DC system";
    case 7:
      return "Inverter";
    case 8:
      return "Water heater";
    default:
      return "Unknown";
  }
}

static const char *device_type_text(int value) {
  switch (value) {
    // BMV-7xx HEX protocol document, product id list
    case 0x200:
      return "BMV-600S";
    case 0x201:
      return "BMV-602S";
    case 0x202:
      return "BMV-600HS";
    case 0x203:
      return "BMV-700";
    case 0x204:
      return "BMV-702";
    case 0x205:
      return "BMV-700H";
    case 0x0300:
      return "BlueSolar MPPT 70|15";
    case 0xA040:
      return "BlueSolar MPPT 75|50";
    case 0xA041:
      return "BlueSolar MPPT 150|35";
    case 0xA042:
      return "BlueSolar MPPT 75|15";
    case 0xA043:
      return "BlueSolar MPPT 100|15";
    case 0xA044:
      return "BlueSolar MPPT 100|30";
    case 0xA045:
      return "BlueSolar MPPT 100|50";
    case 0xA046:
      return "BlueSolar MPPT 150|70";
    case 0xA047:
      return "BlueSolar MPPT 150|100";
    case 0xA049:
      return "BlueSolar MPPT 100|50 rev2";
    case 0xA04A:
      return "BlueSolar MPPT 100|30 rev2";
    case 0xA04B:
      return "BlueSolar MPPT 150|35 rev2";
    case 0xA04C:
      return "BlueSolar MPPT 75|10";
    case 0xA04D:
      return "BlueSolar MPPT 150|45";
    case 0xA04E:
      return "BlueSolar MPPT 150|60";
    case 0xA04F:
      return "BlueSolar MPPT 150|85";
    case 0xA050:
      return "SmartSolar MPPT 250|100";
    case 0xA051:
      return "SmartSolar MPPT 150|100";
    case 0xA052:
      return "SmartSolar MPPT 150|85";
    case 0xA053:
      return "SmartSolar MPPT 75|15";
    case 0xA075:
      return "SmartSolar MPPT 75|15 rev2";
    case 0xA054:
      return "SmartSolar MPPT 75|10";
    case 0xA074:
      return "SmartSolar MPPT 75|10 rev2";
    case 0xA055:
      return "SmartSolar MPPT 100|15";
    case 0xA056:
      return "SmartSolar MPPT 100|30";
    case 0xA073:
      return "SmartSolar MPPT 150|45 rev3";
    case 0xA057:
      return "SmartSolar MPPT 100|50";
    case 0xA058:
      return "SmartSolar MPPT 150|35";
    case 0xA059:
      return "SmartSolar MPPT 150|100 rev2";
    case 0xA05A:
      return "SmartSolar MPPT 150|85 rev2";
    case 0xA05B:
      return "SmartSolar MPPT 250|70";
    case 0xA05C:
      return "SmartSolar MPPT 250|85";
    case 0xA05D:
      return "SmartSolar MPPT 250|60";
    case 0xA05E:
      return "SmartSolar MPPT 250|45";
    case 0xA05F:
      return "SmartSolar MPPT 100|20";
    case 0xA060:
      return "SmartSolar MPPT 100|20 48V";
    case 0xA061:
      return "SmartSolar MPPT 150|45";
    case 0xA062:
      return "SmartSolar MPPT 150|60";
    case 0xA063:
      return "SmartSolar MPPT 150|70";
    case 0xA064:
      return "SmartSolar MPPT 250|85 rev2";
    case 0xA065:
      return "SmartSolar MPPT 250|100 rev2";
    case 0xA066:
      return "BlueSolar MPPT 100|20";
    case 0xA067:
      return "BlueSolar MPPT 100|20 48V";
    case 0xA068:
      return "SmartSolar MPPT 250|60 rev2";
    case 0xA069:
      return "SmartSolar MPPT 250|70 rev2";
    case 0xA06A:
      return "SmartSolar MPPT 150|45 rev2";
    case 0xA06B:
      return "SmartSolar MPPT 150|60 rev2";
    case 0xA06C:
      return "SmartSolar MPPT 150|70 rev2";
    case 0xA06D:
      return "SmartSolar MPPT 150|85 rev3";
    case 0xA06E:
      return "SmartSolar MPPT 150|100 rev3";
    case 0xA06F:
      return "BlueSolar MPPT 150|45 rev2";
    case 0xA070:
      return "BlueSolar MPPT 150|60 rev2";
    case 0xA071:
      return "BlueSolar MPPT 150|70 rev2";
    case 0xA07D:
      return "BlueSolar MPPT 75|15 rev3";
    case 0xA102:
      return "SmartSolar MPPT VE.Can 150/70";
    case 0xA103:
      return "SmartSolar MPPT VE.Can 150/45";
    case 0xA104:
      return "SmartSolar MPPT VE.Can 150/60";
    case 0xA105:
      return "SmartSolar MPPT VE.Can 150/85";
    case 0xA106:
      return "SmartSolar MPPT VE.Can 150/100";
    case 0xA107:
      return "SmartSolar MPPT VE.Can 250/45";
    case 0xA108:
      return "SmartSolar MPPT VE.Can 250/60";
    case 0xA109:
      return "SmartSolar MPPT VE.Can 250/70";
    case 0xA10A:
      return "SmartSolar MPPT VE.Can 250/85";
    case 0xA10B:
      return "SmartSolar MPPT VE.Can 250/100";
    case 0xA10C:
      return "SmartSolar MPPT VE.Can 150/70 rev2";
    case 0xA10D:
      return "SmartSolar MPPT VE.Can 150/85 rev2";
    case 0xA10E:
      return "SmartSolar MPPT VE.Can 150/100 rev2";
    case 0xA10F:
      return "BlueSolar MPPT VE.Can 150/100";
    case 0xA112:
      return "BlueSolar MPPT VE.Can 250/70";
    case 0xA113:
      return "BlueSolar MPPT VE.Can 250/100";
    case 0xA114:
      return "SmartSolar MPPT VE.Can 250/70 rev2";
    case 0xA115:
      return "SmartSolar MPPT VE.Can 250/100 rev2";
    case 0xA116:
      return "SmartSolar MPPT VE.Can 250/85 rev2";
    case 0xA201:
      return "Phoenix Inverter 12V 250VA 230V";
    case 0xA202:
      return "Phoenix Inverter 24V 250VA 230V";
    case 0xA204:
      return "Phoenix Inverter 48V 250VA 230V";
    case 0xA211:
      return "Phoenix Inverter 12V 375VA 230V";
    case 0xA212:
      return "Phoenix Inverter 24V 375VA 230V";
    case 0xA214:
      return "Phoenix Inverter 48V 375VA 230V";
    case 0xA221:
      return "Phoenix Inverter 12V 500VA 230V";
    case 0xA222:
      return "Phoenix Inverter 24V 500VA 230V";
    case 0xA224:
      return "Phoenix Inverter 48V 500VA 230V";
    case 0xA231:
      return "Phoenix Inverter 12V 250VA 230V";
    case 0xA232:
      return "Phoenix Inverter 24V 250VA 230V";
    case 0xA234:
      return "Phoenix Inverter 48V 250VA 230V";
    case 0xA239:
      return "Phoenix Inverter 12V 250VA 120V";
    case 0xA23A:
      return "Phoenix Inverter 24V 250VA 120V";
    case 0xA23C:
      return "Phoenix Inverter 48V 250VA 120V";
    case 0xA241:
      return "Phoenix Inverter 12V 375VA 230V";
    case 0xA242:
      return "Phoenix Inverter 24V 375VA 230V";
    case 0xA244:
      return "Phoenix Inverter 48V 375VA 230V";
    case 0xA249:
      return "Phoenix Inverter 12V 375VA 120V";
    case 0xA24A:
      return "Phoenix Inverter 24V 375VA 120V";
    case 0xA24C:
      return "Phoenix Inverter 48V 375VA 120V";
    case 0xA251:
      return "Phoenix Inverter 12V 500VA 230V";
    case 0xA252:
      return "Phoenix Inverter 24V 500VA 230V";
    case 0xA254:
      return "Phoenix Inverter 48V 500VA 230V";
    case 0xA259:
      return "Phoenix Inverter 12V 500VA 120V";
    case 0xA25A:
      return "Phoenix Inverter 24V 500VA 120V";
    case 0xA25C:
      return "Phoenix Inverter 48V 500VA 120V";
    case 0xA261:
      return "Phoenix Inverter 12V 800VA 230V";
    case 0xA262:
      return "Phoenix Inverter 24V 800VA 230V";
    case 0xA264:
      return "Phoenix Inverter 48V 800VA 230V";
    case 0xA269:
      return "Phoenix Inverter 12V 800VA 120V";
    case 0xA26A:
      return "Phoenix Inverter 24V 800VA 120V";
    case 0xA26C:
      return "Phoenix Inverter 48V 800VA 120V";
    case 0xA271:
      return "Phoenix Inverter 12V 1200VA 230V";
    case 0xA272:
      return "Phoenix Inverter 24V 1200VA 230V";
    case 0xA274:
      return "Phoenix Inverter 48V 1200VA 230V";
    case 0xA279:
      return "Phoenix Inverter 12V 1200VA 120V";
    case 0xA2F9:
      return "Phoenix Inverter 12V 1200VA 120Vac 64k HS";
    case 0xA27A:
      return "Phoenix Inverter 24V 1200VA 120V";
    case 0xA27C:
      return "Phoenix Inverter 48V 1200VA 120V";
    case 0xA281:
      return "Phoenix Inverter 12V 1600VA 230V";
    case 0xA282:
      return "Phoenix Inverter 24V 1600VA 230V";
    case 0xA284:
      return "Phoenix Inverter 48V 1600VA 230V";
    case 0xA291:
      return "Phoenix Inverter 12V 2000VA 230V";
    case 0xA292:
      return "Phoenix Inverter 24V 2000VA 230V";
    case 0xA294:
      return "Phoenix Inverter 48V 2000VA 230V";
    case 0xA2A1:
      return "Phoenix Inverter 12V 3000VA 230V";
    case 0xA2A2:
      return "Phoenix Inverter 24V 3000VA 230V";
    case 0xA2A4:
      return "Phoenix Inverter 48V 3000VA 230V";
    case 0xA30A:
      return "Blue Smart IP65 Charger 12|25";
    case 0xA332:
      return "Blue Smart IP22 Charger 24|8";
    case 0xA334:
      return "Blue Smart IP22 Charger 24|12";
    case 0xA336:
      return "Blue Smart IP22 Charger 24|16";
    case 0xA340:
      return "Phoenix Smart IP43 Charger 12|50 (1+1)";
    case 0xA341:
      return "Phoenix Smart IP43 Charger 12|50 (3)";
    case 0xA342:
      return "Phoenix Smart IP43 Charger 24|25 (1+1)";
    case 0xA343:
      return "Phoenix Smart IP43 Charger 24|25 (3)";
    case 0xA344:
      return "Phoenix Smart IP43 Charger 12|30 (1+1)";
    case 0xA345:
      return "Phoenix Smart IP43 Charger 12|30 (3)";
    case 0xA346:
      return "Phoenix Smart IP43 Charger 24|16 (1+1)";
    case 0xA347:
      return "Phoenix Smart IP43 Charger 24|16 (3)";
    case 0xA350:
      return "Phoenix Smart IP43 Charger 12|50 (1+1) 120-240V";
    case 0xA381:
      return "BMV-712 Smart";
    case 0xA382:
      return "BMV-710H Smart";
    case 0xA383:
      return "BMV-712 Smart Rev2";
    case 0xA389:
      return "SmartShunt 500A/50mV";
    case 0xA38A:
      return "SmartShunt 1000A/50mV";
    case 0xA38B:
      return "SmartShunt 2000A/50mV";
    case 0xC030:
      return "SmartShunt IP65 500A/50mV";
    case 0xA401:
      return "Inverter RS Solar 48V 6000VA";
    case 0xA442:
      return "Multi RS Solar 48V 6000VA 230V";
    case 0xA443:
      // Victron's own data (gui-v2, venus-docker) names 0xA442 and 0xA443 the same, the variant is not published
      return "Multi RS Solar 48V 6000VA";
    // Additional PIDs mentioned in VE.Direct-HEX-Protocol specifications
    case 0xA2B1:
      return "Phoenix Inverter Smart 12V 5000VA 230Vac 64k";
    case 0xA2B2:
      return "Phoenix Inverter Smart 24V 5000VA 230Vac 64k";
    case 0xA2B4:
      return "Phoenix Inverter Smart 48V 5000VA 230Vac 64k";
    case 0xA2E1:
      return "Phoenix Inverter 12V 800VA 230Vac 64k HS";
    case 0xA2E2:
      return "Phoenix Inverter 24V 800VA 230Vac 64k HS";
    case 0xA2E4:
      return "Phoenix Inverter 48V 800VA 230Vac 64k HS";
    case 0xA2E9:
      return "Phoenix Inverter 12V 800VA 120Vac 64k HS";
    case 0xA2EA:
      return "Phoenix Inverter 24V 800VA 120Vac 64k HS";
    case 0xA2EC:
      return "Phoenix Inverter 48V 800VA 120Vac 64k HS";
    case 0xA2F1:
      return "Phoenix Inverter 12V 1200VA 230Vac 64k HS";
    case 0xA2F2:
      return "Phoenix Inverter 24V 1200VA 230Vac 64k HS";
    case 0xA2F4:
      return "Phoenix Inverter 48V 1200VA 230Vac 64k HS";
    case 0xA2FA:
      return "Phoenix Inverter 24V 1200VA 120Vac 64k HS";
    case 0xA2FC:
      return "Phoenix Inverter 48V 1200VA 120Vac 64k HS";
    case 0xA3F0:
      return "Orion XS 12V/12V-50A";
    case 0xA3F1:
      return "Orion XS 1400";
    case 0xA3F2:
      return "Orion XS 12V/12V-70A";
    case 0xA048:
      return "BlueSolar MPPT 75|50 rev2";
    case 0xA072:
      return "BlueSolar MPPT 150|45 rev3";
    case 0xA076:
      return "BlueSolar MPPT 100|30 rev3";
    case 0xA077:
      return "BlueSolar MPPT 100|50 rev3";
    case 0xA078:
      return "BlueSolar MPPT 150|35 rev3";
    case 0xA079:
      return "BlueSolar MPPT 75|10 rev2";
    case 0xA07A:
      return "BlueSolar MPPT 75|15 rev2";
    case 0xA07B:
      return "BlueSolar MPPT 100|15 rev2";
    case 0xA07C:
      return "BlueSolar MPPT 75/10 rev3";
    case 0xA07E:
      return "SmartSolar MPPT 100/30 12V";
    case 0xA07F:
      return "All-In-1 SmartSolar MPPT 75/15 12V";
    case 0xA080:
      return "SmartSolar MPPT 250|60 rev3";
    case 0xA081:
      return "SmartSolar MPPT 250|70 rev3";
    case 0xA110:
      return "SmartSolar MPPT RS 450/100";
    case 0xA111:
      return "SmartSolar MPPT RS 450/200";
    case 0xA117:
      return "BlueSolar MPPT VE.Can 150|100 rev2";
    default:
      // Victron assigns the whole range 0xA3F0..0xA3FF to the Orion XS family (gui-v2 src/productinfo.h,
      // ProductId_OrionXs_Min / ProductId_OrionXs_Max)
      if (value >= 0xA3F0 && value <= 0xA3FF)
        return "Orion XS";
      return "Unknown";
  }
}

static std::string off_reason_text(uint32_t mask) {
  bool first = true;
  std::string value_list;

  if (mask) {
    for (uint8_t i = 0; i < OFF_REASONS_SIZE; i++) {
      if (mask & (1 << i)) {
        if (first) {
          first = false;
        } else {
          value_list.append(";");
        }
        value_list.append(OFF_REASONS[i]);
      }
    }
  }

  return value_list;
}

// The value as an integer number; '---' (no value, e.g. BMV not synchronised), an
// empty value or other text are unknown instead of 0
float VictronComponent::number_() const {
  const char *start = this->value_.c_str();
  char *end = nullptr;
  const auto value = strtol(start, &end, 10);
  if (end == start || *end != '\0')
    return NAN;
  return static_cast<float>(value);
}

void VictronComponent::handle_value_() {
  int value;

  if (label_ == "V") {
    this->publish_state_(battery_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "V2") {
    // mV to V
    this->publish_state_(battery_voltage_2_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "V3") {
    // mV to V
    this->publish_state_(battery_voltage_3_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "VS") {
    // mV to V
    this->publish_state_(auxiliary_battery_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "VM") {
    // mV to V
    this->publish_state_(midpoint_voltage_of_the_battery_bank_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "DM") {
    // Per mill to %
    this->publish_state_(midpoint_deviation_of_the_battery_bank_sensor_, this->number_() * 0.10f);
    return;
  }

  if (label_ == "VPV") {
    // mV to V
    this->publish_state_(panel_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "PPV") {
    this->publish_state_(panel_power_sensor_, this->number_());
    return;
  }

  if (label_ == "I") {
    // mA to A
    this->publish_state_(battery_current_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "I2") {
    // mA to A
    this->publish_state_(battery_current_2_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "I3") {
    // mA to A
    this->publish_state_(battery_current_3_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "IL") {
    this->publish_state_(load_current_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "LOAD") {
    this->publish_state_(load_state_binary_sensor_, value_ == "ON" || value_ == "On");
    return;
  }

  if (label_ == "T") {
    if (value_ == "---") {
      this->publish_state_(battery_temperature_sensor_, NAN);
      return;
    }

    this->publish_state_(battery_temperature_sensor_, this->number_());
    return;
  }

  if (label_ == "P") {
    this->publish_state_(instantaneous_power_sensor_, this->number_());
    return;
  }

  if (label_ == "CE") {
    // mAh -> Ah
    this->publish_state_(consumed_amp_hours_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "SOC") {
    // Per mill to %
    this->publish_state_(state_of_charge_sensor_, this->number_() * 0.10f);
    return;
  }

  if (label_ == "TTG") {
    // -1: infinite, the battery is not discharging
    const float ttg = this->number_();
    this->publish_state_(time_to_go_sensor_, ttg == -1.0f ? NAN : ttg);
    return;
  }

  if (label_ == "Alarm") {
    this->publish_state_(alarm_condition_active_text_sensor_, value_);
    return;
  }

  if (label_ == "Relay") {
    this->publish_state_(relay_state_binary_sensor_, value_ == "ON" || value_ == "On");
    return;
  }

  if (label_ == "AR") {
    this->publish_state_(alarm_reason_text_sensor_, reason_text(strtoul(value_.c_str(), nullptr, 10), "No alarm"));
    return;
  }

  if (label_ == "OR") {
    // Format: 0x00000001
    if (value_.size() > 2 && value_[0] == '0' && (value_[1] == 'x' || value_[1] == 'X')) {
      auto off_reason_bitmask = parse_hex<uint32_t>(value_.c_str() + 2, value_.size() - 2);
      if (off_reason_bitmask) {
        this->publish_state_(off_reason_bitmask_sensor_, *off_reason_bitmask);
        this->publish_state_(off_reason_text_sensor_, off_reason_text(*off_reason_bitmask));
      }
    }
    return;
  }

  if (label_ == "H1") {
    // mAh -> Ah
    this->publish_state_(depth_of_the_deepest_discharge_sensor_, this->number_() / 1000.0);
    return;
  }

  if (label_ == "H2") {
    // mAh -> Ah
    this->publish_state_(depth_of_the_last_discharge_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "H3") {
    // mAh -> Ah
    this->publish_state_(depth_of_the_average_discharge_sensor_, this->number_() / 1000.0);
    return;
  }

  if (label_ == "H4") {
    this->publish_state_(number_of_charge_cycles_sensor_, this->number_());
    return;
  }

  if (label_ == "H5") {
    this->publish_state_(number_of_full_discharges_sensor_, this->number_());
    return;
  }

  if (label_ == "H6") {
    if (value_ == "---") {
      this->publish_state_(cumulative_amp_hours_drawn_sensor_, NAN);
      return;
    }

    // mAh -> Ah
    this->publish_state_(cumulative_amp_hours_drawn_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "H7") {
    // mV to V
    this->publish_state_(min_battery_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "H8") {
    // mV to V
    this->publish_state_(max_battery_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "H9") {
    if (value_ == "---") {
      this->publish_state_(last_full_charge_sensor_, NAN);
      return;
    }

    // sec -> min
    this->publish_state_(last_full_charge_sensor_, this->number_() / 60.0f);
    return;
  }

  if (label_ == "H10") {
    if (value_ == "---") {
      this->publish_state_(number_of_automatic_synchronizations_sensor_, NAN);
      return;
    }

    this->publish_state_(number_of_automatic_synchronizations_sensor_, this->number_());
    return;
  }

  if (label_ == "H11") {
    this->publish_state_(number_of_low_main_voltage_alarms_sensor_, this->number_());
    return;
  }

  if (label_ == "H12") {
    this->publish_state_(number_of_high_main_voltage_alarms_sensor_, this->number_());
    return;
  }

  if (label_ == "H13") {
    this->publish_state_(number_of_low_auxiliary_voltage_alarms_sensor_, this->number_());
    return;
  }

  if (label_ == "H14") {
    this->publish_state_(number_of_high_auxiliary_voltage_alarms_sensor_, this->number_());
    return;
  }

  if (label_ == "H15") {
    // mV to V
    this->publish_state_(min_auxiliary_battery_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  if (label_ == "H16") {
    // mV to V
    this->publish_state_(max_auxiliary_battery_voltage_sensor_, this->number_() / 1000.0f);
    return;
  }

  // "H17"    0.01 kWh   Amount of discharged energy (BMV) / Amount of produced energy (DC monitor)
  if (label_ == "H17") {
    // Wh
    this->publish_state_(amount_of_discharged_energy_sensor_, this->number_() * 10.0f);
    return;
  }

  // "H18"    0.01 kWh   Amount of charged energy (BMV) / Amount of consumed energy (DC monitor)
  if (label_ == "H18") {
    // Wh
    this->publish_state_(amount_of_charged_energy_sensor_, this->number_() * 10.0f);
    return;
  }

  if (label_ == "H19") {
    this->publish_state_(yield_total_sensor_, this->number_() * 10.0f);
    return;
  }

  if (label_ == "H20") {
    this->publish_state_(yield_today_sensor_, this->number_() * 10.0f);
    return;
  }

  if (label_ == "H21") {
    this->publish_state_(max_power_today_sensor_, this->number_());
    return;
  }

  if (label_ == "H22") {
    this->publish_state_(yield_yesterday_sensor_, this->number_() * 10.0f);
    return;
  }

  if (label_ == "H23") {
    this->publish_state_(max_power_yesterday_sensor_, this->number_());
    return;
  }

  if (label_ == "ERR") {
    value = strtol(value_.c_str(), nullptr, 10);
    this->publish_state_(error_code_sensor_, value);
    this->publish_state_(error_text_sensor_, error_code_text(value));
    return;
  }

  if (label_ == "CS") {
    value = strtol(value_.c_str(), nullptr, 10);
    this->publish_state_(charging_mode_id_sensor_, (float) value);
    this->publish_state_(charging_mode_text_sensor_, charging_mode_text(value));
    return;
  }

  // "BMV"               Model description (deprecated)
  if (label_ == "BMV") {
    this->publish_state_(model_description_text_sensor_, value_);
    return;
  }

  if (label_ == "FW") {
    if (this->firmware_version_text_sensor_ == nullptr || this->firmware_version_text_sensor_->has_state())
      return;

    // 208 or 0208: version 2.08; C208: release candidate C of 2.08
    std::string text = value_;
    std::string candidate;
    if (!text.empty() && isalpha(static_cast<unsigned char>(text[0]))) {
      candidate = text.substr(0, 1);
      text.erase(0, 1);
    }
    while (text.size() > 3 && text[0] == '0')
      text.erase(0, 1);
    if (text.size() > 2)
      text.insert(text.size() - 2, ".");
    if (!candidate.empty())
      text += "-rc-" + candidate;
    this->publish_state_once_(firmware_version_text_sensor_, text);
    return;
  }

  if (label_ == "FWE") {
    if (this->firmware_version_24bit_text_sensor_ == nullptr || this->firmware_version_24bit_text_sensor_->has_state())
      return;

    // Up to 6 hex digits, zero padding optional: 0208FF and 208FF are both 2.08-official
    if (value_.size() == 5 || value_.size() == 6) {
      auto version = parse_hex<uint32_t>(value_.c_str(), value_.size());
      if (version) {
        this->publish_state_once_(firmware_version_24bit_text_sensor_, hex::format_version_24bit(*version));
        return;
      }
    }

    this->publish_state_once_(firmware_version_24bit_text_sensor_, value_);
    return;
  }

  if (label_ == "PID") {
    this->publish_state_once_(device_type_text_sensor_, device_type_text(strtol(value_.c_str(), nullptr, 0)));
    return;
  }

  if (label_ == "SER#") {
    this->publish_state_once_(serial_number_text_sensor_, value_);
    return;
  }

  if (label_ == "HC#") {
    this->publish_state_once_(hardware_revision_text_sensor_, value_);
    return;
  }

  if (label_ == "HSDS") {
    this->publish_state_(day_number_sensor_, this->number_());
    return;
  }

  if (label_ == "MODE") {
    value = strtol(value_.c_str(), nullptr, 10);
    this->publish_state_(device_mode_id_sensor_, (float) value);
    this->publish_state_(device_mode_text_sensor_, device_mode_text(value));
    return;
  }

  if (label_ == "AC_OUT_V") {
    this->publish_state_(ac_out_voltage_sensor_, this->number_() / 100.0f);
    return;
  }

  if (label_ == "AC_OUT_I") {
    // Negative values while idle are shown as 0; NAN (no number) stays unknown
    const float current = this->number_() / 10.0f;
    this->publish_state_(ac_out_current_sensor_, current < 0.0f ? 0.0f : current);
    return;
  }

  if (label_ == "AC_OUT_S") {
    this->publish_state_(ac_out_apparent_power_sensor_, this->number_());
    return;
  }

  if (label_ == "WARN") {
    value = strtol(value_.c_str(), nullptr, 10);
    this->publish_state_(warning_code_sensor_, value);
    this->publish_state_(warning_text_sensor_, reason_text(value, "No warning"));
    return;
  }

  if (label_ == "MPPT") {
    value = strtol(value_.c_str(), nullptr, 10);
    this->publish_state_(tracking_mode_id_sensor_, (float) value);
    this->publish_state_(tracking_mode_text_sensor_, tracking_mode_text(value));
    return;
  }

  if (label_ == "MON") {
    value = strtol(value_.c_str(), nullptr, 10);
    this->publish_state_(dc_monitor_mode_id_sensor_, (float) value);
    this->publish_state_(dc_monitor_mode_text_sensor_, dc_monitor_mode_text(value));
    return;
  }

  if (label_ == "DC_IN_V") {
    this->publish_state_(dc_input_voltage_sensor_, this->number_() / 100.0f);
    return;
  }

  if (label_ == "DC_IN_I") {
    this->publish_state_(dc_input_current_sensor_, this->number_() / 10.0f);
    return;
  }

  if (label_ == "DC_IN_P") {
    this->publish_state_(dc_input_power_sensor_, this->number_());
    return;
  }

  ESP_LOGD(TAG, "Unhandled property: %s %s", label_.c_str(), value_.c_str());
}

void VictronComponent::publish_state_(binary_sensor::BinarySensor *binary_sensor, const bool &state) {
  if (binary_sensor == nullptr)
    return;

  if (!this->validate_checksum_) {
    binary_sensor->publish_state(state);
    return;
  }
  this->staged_binaries_.push_back({binary_sensor, state});
}

void VictronComponent::publish_state_(sensor::Sensor *sensor, float value) {
  if (sensor == nullptr)
    return;

  if (!this->validate_checksum_) {
    sensor->publish_state(value);
    return;
  }
  this->staged_numerics_.push_back({sensor, value});
}

void VictronComponent::publish_state_(text_sensor::TextSensor *text_sensor, const std::string &state) {
  if (text_sensor == nullptr)
    return;

  if (!this->validate_checksum_) {
    text_sensor->publish_state(state);
    return;
  }
  this->staged_texts_.push_back({text_sensor, state});
}

void VictronComponent::publish_state_(text_sensor::TextSensor *text_sensor, const char *state) {
  if (text_sensor == nullptr)
    return;

  if (!this->validate_checksum_) {
    text_sensor->publish_state(state);
    return;
  }
  this->staged_texts_.push_back({text_sensor, state});
}

void VictronComponent::publish_state_once_(text_sensor::TextSensor *text_sensor, const std::string &state) {
  if (text_sensor == nullptr || text_sensor->has_state())
    return;

  this->publish_state_(text_sensor, state);
}

void VictronComponent::publish_state_once_(text_sensor::TextSensor *text_sensor, const char *state) {
  if (text_sensor == nullptr || text_sensor->has_state())
    return;

  this->publish_state_(text_sensor, state);
}

}  // namespace esphome::victron
