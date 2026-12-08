#pragma once

#include <array>
#include <string>
#include <vector>
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/version.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/uart/uart.h"
#include "hex_client.h"
#include "hex_codec.h"
#include "hex_register.h"

namespace esphome::victron {

class VictronComponent : public uart::UARTDevice, public Component {
 public:
  void set_throttle(uint32_t throttle) {
    this->throttle_ = throttle;
    // VE.Direct devices send each block type once per period. Round the interval
    // to whole periods and put the threshold halfway between two blocks, so
    // jitter never decides whether a block is published.
    const uint32_t periods = (throttle + BLOCK_PERIOD_MS / 2) / BLOCK_PERIOD_MS;
    this->throttle_threshold_ = periods == 0 ? 0 : periods * BLOCK_PERIOD_MS - BLOCK_PERIOD_MS / 2;
  }
  void set_validate_checksum(bool validate_checksum) { this->validate_checksum_ = validate_checksum; }
  // Text-mode sensors become unknown when no valid block arrived for this long; 0 disables
  void set_data_timeout(uint32_t timeout) { this->data_timeout_ = timeout; }
  void add_timeout_sensor(sensor::Sensor *sensor) { this->timeout_sensors_.push_back(sensor); }
  // Binary sensors can be made unknown since ESPHome 2025.7.0 (invalidate_state)
  void add_timeout_binary_sensor(binary_sensor::BinarySensor *sensor) {
    this->timeout_binary_sensors_.push_back(sensor);
  }

  // VE.Direct HEX-mode, see docs/hex-mode.md
  void set_hex_mode(bool hex_mode) { this->hex_mode_ = hex_mode; }
  void set_hex_update_interval(uint32_t interval) { this->hex_update_interval_ = interval; }
  void set_hex_request_timeout(uint32_t timeout) { this->hex_client_.set_timeout(timeout); }
  void set_hex_retries(uint8_t retries) { this->hex_client_.set_retries(retries); }
  void set_hex_keepalive(uint32_t keepalive) { this->hex_keepalive_ = keepalive; }
  void set_hex_min_write_interval(uint32_t interval) { this->hex_min_write_interval_ = interval; }
  void register_hex_binding(HexBinding *binding) {
    binding->set_parent(this);
    this->hex_bindings_.push_back(binding);
  }
  bool is_hex_online() const { return this->hex_online_; }
  // Queues a Set of a numeric register. Rejected (false) when offline, out of
  // range, or an NVM register is written again within min_write_interval.
  // A value equal to the last read value is not written (true) unless `force`.
  bool write_register(uint16_t id, hex::Type type, int64_t value, bool nvm, bool force = false);
  // Queues a Get; the value reaches the bindings and the on_hex_frame trigger
  bool read_register(uint16_t id);
  // Value the register will have once queued writes are done: the last queued
  // Set, or `known` (the last value read) when no Set of it is pending
  int64_t expected_raw(uint16_t id, int64_t known) const;
  template<typename F> void add_on_hex_frame_callback(F &&callback) {
    this->collect_hex_frames_ = true;
    this->hex_frame_callback_.add(std::forward<F>(callback));
  }
  template<typename F> void add_on_async_callback(F &&callback) {
    this->collect_hex_frames_ = true;
    // Once for all Async frames: the value buffer keeps its capacity
    this->async_value_.reserve(hex::MAX_PAYLOAD);
    this->async_callback_.add(std::forward<F>(callback));
  }
  void reserve_staged_numerics(size_t count) {
    this->staged_numerics_.reserve(this->staged_numerics_.capacity() + count);
  }
  void reserve_staged_binaries(size_t count) {
    this->staged_binaries_.reserve(this->staged_binaries_.capacity() + count);
  }
  void reserve_staged_texts(size_t count) { this->staged_texts_.reserve(this->staged_texts_.capacity() + count); }
  void set_load_state_binary_sensor(binary_sensor::BinarySensor *load_state_binary_sensor) {
    load_state_binary_sensor_ = load_state_binary_sensor;
  }
  void set_relay_state_binary_sensor(binary_sensor::BinarySensor *relay_state_binary_sensor) {
    relay_state_binary_sensor_ = relay_state_binary_sensor;
  }
  void set_max_power_yesterday_sensor(sensor::Sensor *max_power_yesterday_sensor) {
    max_power_yesterday_sensor_ = max_power_yesterday_sensor;
  }
  void set_max_power_today_sensor(sensor::Sensor *max_power_today_sensor) {
    max_power_today_sensor_ = max_power_today_sensor;
  }
  void set_yield_total_sensor(sensor::Sensor *yield_total_sensor) { yield_total_sensor_ = yield_total_sensor; }
  void set_yield_yesterday_sensor(sensor::Sensor *yield_yesterday_sensor) {
    yield_yesterday_sensor_ = yield_yesterday_sensor;
  }
  void set_yield_today_sensor(sensor::Sensor *yield_today_sensor) { yield_today_sensor_ = yield_today_sensor; }
  void set_panel_voltage_sensor(sensor::Sensor *panel_voltage_sensor) { panel_voltage_sensor_ = panel_voltage_sensor; }
  void set_panel_power_sensor(sensor::Sensor *panel_power_sensor) { panel_power_sensor_ = panel_power_sensor; }
  void set_battery_voltage_sensor(sensor::Sensor *battery_voltage_sensor) {
    battery_voltage_sensor_ = battery_voltage_sensor;
  }
  void set_battery_voltage_2_sensor(sensor::Sensor *battery_voltage_2_sensor) {
    battery_voltage_2_sensor_ = battery_voltage_2_sensor;
  }
  void set_battery_voltage_3_sensor(sensor::Sensor *battery_voltage_3_sensor) {
    battery_voltage_3_sensor_ = battery_voltage_3_sensor;
  }
  void set_auxiliary_battery_voltage_sensor(sensor::Sensor *auxiliary_battery_voltage_sensor) {
    auxiliary_battery_voltage_sensor_ = auxiliary_battery_voltage_sensor;
  }
  void set_midpoint_voltage_of_the_battery_bank_sensor(sensor::Sensor *midpoint_voltage_of_the_battery_bank_sensor) {
    midpoint_voltage_of_the_battery_bank_sensor_ = midpoint_voltage_of_the_battery_bank_sensor;
  }
  void set_midpoint_deviation_of_the_battery_bank_sensor(
      sensor::Sensor *midpoint_deviation_of_the_battery_bank_sensor) {
    midpoint_deviation_of_the_battery_bank_sensor_ = midpoint_deviation_of_the_battery_bank_sensor;
  }
  void set_battery_current_sensor(sensor::Sensor *battery_current_sensor) {
    battery_current_sensor_ = battery_current_sensor;
  }
  void set_battery_current_2_sensor(sensor::Sensor *battery_current_2_sensor) {
    battery_current_2_sensor_ = battery_current_2_sensor;
  }
  void set_battery_current_3_sensor(sensor::Sensor *battery_current_3_sensor) {
    battery_current_3_sensor_ = battery_current_3_sensor;
  }
  void set_ac_out_voltage_sensor(sensor::Sensor *ac_out_voltage_sensor) {
    ac_out_voltage_sensor_ = ac_out_voltage_sensor;
  }
  void set_ac_out_current_sensor(sensor::Sensor *ac_out_current_sensor) {
    ac_out_current_sensor_ = ac_out_current_sensor;
  }
  void set_ac_out_apparent_power_sensor(sensor::Sensor *ac_out_apparent_power_sensor) {
    ac_out_apparent_power_sensor_ = ac_out_apparent_power_sensor;
  }
  void set_load_current_sensor(sensor::Sensor *load_current_sensor) { load_current_sensor_ = load_current_sensor; }
  void set_day_number_sensor(sensor::Sensor *day_number_sensor) { day_number_sensor_ = day_number_sensor; }
  void set_charging_mode_id_sensor(sensor::Sensor *charging_mode_id_sensor) {
    charging_mode_id_sensor_ = charging_mode_id_sensor;
  }
  void set_error_code_sensor(sensor::Sensor *error_code_sensor) { error_code_sensor_ = error_code_sensor; }
  void set_warning_code_sensor(sensor::Sensor *warning_code_sensor) { warning_code_sensor_ = warning_code_sensor; }
  void set_tracking_mode_id_sensor(sensor::Sensor *tracking_mode_id_sensor) {
    tracking_mode_id_sensor_ = tracking_mode_id_sensor;
  }
  void set_device_mode_id_sensor(sensor::Sensor *device_mode_id_sensor) {
    device_mode_id_sensor_ = device_mode_id_sensor;
  }
  void set_dc_monitor_mode_id_sensor(sensor::Sensor *dc_monitor_mode_id_sensor) {
    dc_monitor_mode_id_sensor_ = dc_monitor_mode_id_sensor;
  }

  void set_charging_mode_text_sensor(text_sensor::TextSensor *charging_mode_text_sensor) {
    charging_mode_text_sensor_ = charging_mode_text_sensor;
  }
  void set_error_text_sensor(text_sensor::TextSensor *error_text_sensor) { error_text_sensor_ = error_text_sensor; }
  void set_warning_text_sensor(text_sensor::TextSensor *warning_text_sensor) {
    warning_text_sensor_ = warning_text_sensor;
  }
  void set_tracking_mode_text_sensor(text_sensor::TextSensor *tracking_mode_text_sensor) {
    tracking_mode_text_sensor_ = tracking_mode_text_sensor;
  }
  void set_device_mode_text_sensor(text_sensor::TextSensor *device_mode_text_sensor) {
    device_mode_text_sensor_ = device_mode_text_sensor;
  }
  void set_firmware_version_text_sensor(text_sensor::TextSensor *firmware_version_text_sensor) {
    firmware_version_text_sensor_ = firmware_version_text_sensor;
  }
  void set_firmware_version_24bit_text_sensor(text_sensor::TextSensor *firmware_version_24bit_text_sensor) {
    firmware_version_24bit_text_sensor_ = firmware_version_24bit_text_sensor;
  }
  void set_device_type_text_sensor(text_sensor::TextSensor *device_type_text_sensor) {
    device_type_text_sensor_ = device_type_text_sensor;
  }
  void set_serial_number_text_sensor(text_sensor::TextSensor *serial_number_text_sensor) {
    serial_number_text_sensor_ = serial_number_text_sensor;
  }
  void set_hardware_revision_text_sensor(text_sensor::TextSensor *hardware_revision_text_sensor) {
    hardware_revision_text_sensor_ = hardware_revision_text_sensor;
  }
  void set_dc_monitor_mode_text_sensor(text_sensor::TextSensor *dc_monitor_mode_text_sensor) {
    dc_monitor_mode_text_sensor_ = dc_monitor_mode_text_sensor;
  }

  void set_battery_temperature_sensor(sensor::Sensor *battery_temperature_sensor) {
    battery_temperature_sensor_ = battery_temperature_sensor;
  }
  void set_instantaneous_power_sensor(sensor::Sensor *instantaneous_power_sensor) {
    instantaneous_power_sensor_ = instantaneous_power_sensor;
  }
  void set_consumed_amp_hours_sensor(sensor::Sensor *consumed_amp_hours_sensor) {
    consumed_amp_hours_sensor_ = consumed_amp_hours_sensor;
  }
  void set_state_of_charge_sensor(sensor::Sensor *state_of_charge_sensor) {
    state_of_charge_sensor_ = state_of_charge_sensor;
  }
  void set_time_to_go_sensor(sensor::Sensor *time_to_go_sensor) { time_to_go_sensor_ = time_to_go_sensor; }
  void set_depth_of_the_deepest_discharge_sensor(sensor::Sensor *depth_of_the_deepest_discharge_sensor) {
    depth_of_the_deepest_discharge_sensor_ = depth_of_the_deepest_discharge_sensor;
  }
  void set_depth_of_the_last_discharge_sensor(sensor::Sensor *depth_of_the_last_discharge_sensor) {
    depth_of_the_last_discharge_sensor_ = depth_of_the_last_discharge_sensor;
  }
  void set_depth_of_the_average_discharge_sensor(sensor::Sensor *depth_of_the_average_discharge_sensor) {
    depth_of_the_average_discharge_sensor_ = depth_of_the_average_discharge_sensor;
  }
  void set_number_of_charge_cycles_sensor(sensor::Sensor *number_of_charge_cycles_sensor) {
    number_of_charge_cycles_sensor_ = number_of_charge_cycles_sensor;
  }
  void set_number_of_full_discharges_sensor(sensor::Sensor *number_of_full_discharges_sensor) {
    number_of_full_discharges_sensor_ = number_of_full_discharges_sensor;
  }
  void set_cumulative_amp_hours_drawn_sensor(sensor::Sensor *cumulative_amp_hours_drawn_sensor) {
    cumulative_amp_hours_drawn_sensor_ = cumulative_amp_hours_drawn_sensor;
  }
  void set_min_battery_voltage_sensor(sensor::Sensor *min_battery_voltage_sensor) {
    min_battery_voltage_sensor_ = min_battery_voltage_sensor;
  }
  void set_max_battery_voltage_sensor(sensor::Sensor *max_battery_voltage_sensor) {
    max_battery_voltage_sensor_ = max_battery_voltage_sensor;
  }
  void set_last_full_charge_sensor(sensor::Sensor *last_full_charge_sensor) {
    last_full_charge_sensor_ = last_full_charge_sensor;
  }
  void set_number_of_automatic_synchronizations_sensor(sensor::Sensor *number_of_automatic_synchronizations_sensor) {
    number_of_automatic_synchronizations_sensor_ = number_of_automatic_synchronizations_sensor;
  }
  void set_number_of_low_main_voltage_alarms_sensor(sensor::Sensor *number_of_low_main_voltage_alarms_sensor) {
    number_of_low_main_voltage_alarms_sensor_ = number_of_low_main_voltage_alarms_sensor;
  }
  void set_number_of_high_main_voltage_alarms_sensor(sensor::Sensor *number_of_high_main_voltage_alarms_sensor) {
    number_of_high_main_voltage_alarms_sensor_ = number_of_high_main_voltage_alarms_sensor;
  }
  void set_number_of_low_auxiliary_voltage_alarms_sensor(
      sensor::Sensor *number_of_low_auxiliary_voltage_alarms_sensor) {
    number_of_low_auxiliary_voltage_alarms_sensor_ = number_of_low_auxiliary_voltage_alarms_sensor;
  }
  void set_number_of_high_auxiliary_voltage_alarms_sensor(
      sensor::Sensor *number_of_high_auxiliary_voltage_alarms_sensor) {
    number_of_high_auxiliary_voltage_alarms_sensor_ = number_of_high_auxiliary_voltage_alarms_sensor;
  }
  void set_min_auxiliary_battery_voltage_sensor(sensor::Sensor *min_auxiliary_battery_voltage_sensor) {
    min_auxiliary_battery_voltage_sensor_ = min_auxiliary_battery_voltage_sensor;
  }
  void set_max_auxiliary_battery_voltage_sensor(sensor::Sensor *max_auxiliary_battery_voltage_sensor) {
    max_auxiliary_battery_voltage_sensor_ = max_auxiliary_battery_voltage_sensor;
  }
  void set_amount_of_discharged_energy_sensor(sensor::Sensor *amount_of_discharged_energy_sensor) {
    amount_of_discharged_energy_sensor_ = amount_of_discharged_energy_sensor;
  }
  void set_amount_of_charged_energy_sensor(sensor::Sensor *amount_of_charged_energy_sensor) {
    amount_of_charged_energy_sensor_ = amount_of_charged_energy_sensor;
  }
  void set_off_reason_bitmask_sensor(sensor::Sensor *off_reason_bitmask_sensor) {
    off_reason_bitmask_sensor_ = off_reason_bitmask_sensor;
  }

  void set_alarm_condition_active_text_sensor(text_sensor::TextSensor *alarm_condition_active_text_sensor) {
    alarm_condition_active_text_sensor_ = alarm_condition_active_text_sensor;
  }
  void set_alarm_reason_text_sensor(text_sensor::TextSensor *alarm_reason_text_sensor) {
    alarm_reason_text_sensor_ = alarm_reason_text_sensor;
  }
  void set_model_description_text_sensor(text_sensor::TextSensor *model_description_text_sensor) {
    model_description_text_sensor_ = model_description_text_sensor;
  }
  void set_off_reason_text_sensor(text_sensor::TextSensor *off_reason_text_sensor) {
    off_reason_text_sensor_ = off_reason_text_sensor;
  }
  void set_dc_input_voltage_sensor(sensor::Sensor *dc_input_voltage_sensor) {
    dc_input_voltage_sensor_ = dc_input_voltage_sensor;
  }
  void set_dc_input_current_sensor(sensor::Sensor *dc_input_current_sensor) {
    dc_input_current_sensor_ = dc_input_current_sensor;
  }
  void set_dc_input_power_sensor(sensor::Sensor *dc_input_power_sensor) {
    dc_input_power_sensor_ = dc_input_power_sensor;
  }

  void setup() override;
  void dump_config() override;
  void loop() override;

  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  // Overridden by the unit tests to control time
  virtual uint32_t get_millis() const { return millis(); }
  void hex_loop_(uint32_t now);
  void handle_hex_complete_(const hex::Request &request, const hex::Frame *response);
  void hex_go_offline_();
  void handle_hex_frame_(uint32_t now);
  void dispatch_register_frame_(const hex::Frame &frame);
  void handle_value_();
  float number_() const;
  void start_block_(uint32_t now);
  struct BlockThrottle {
    uint32_t block_type{0};
    uint32_t last_publish{0};
    bool used{false};
  };
  BlockThrottle *find_block_throttle_(uint32_t block_type);
  void mark_published_();
  void commit_staged_();
  void clear_staged_();
  void publish_state_(binary_sensor::BinarySensor *binary_sensor, const bool &state);
  void publish_state_(sensor::Sensor *sensor, float value);
  void publish_state_(text_sensor::TextSensor *text_sensor, const std::string &state);
  void publish_state_(text_sensor::TextSensor *text_sensor, const char *state);
  void publish_state_once_(text_sensor::TextSensor *text_sensor, const std::string &state);
  void publish_state_once_(text_sensor::TextSensor *text_sensor, const char *state);

  binary_sensor::BinarySensor *load_state_binary_sensor_{nullptr};
  binary_sensor::BinarySensor *relay_state_binary_sensor_{nullptr};

  sensor::Sensor *max_power_yesterday_sensor_{nullptr};
  sensor::Sensor *max_power_today_sensor_{nullptr};
  sensor::Sensor *yield_total_sensor_{nullptr};
  sensor::Sensor *yield_yesterday_sensor_{nullptr};
  sensor::Sensor *yield_today_sensor_{nullptr};
  sensor::Sensor *panel_voltage_sensor_{nullptr};
  sensor::Sensor *panel_power_sensor_{nullptr};
  sensor::Sensor *battery_voltage_sensor_{nullptr};
  sensor::Sensor *battery_voltage_2_sensor_{nullptr};
  sensor::Sensor *battery_voltage_3_sensor_{nullptr};
  sensor::Sensor *auxiliary_battery_voltage_sensor_{nullptr};
  sensor::Sensor *midpoint_voltage_of_the_battery_bank_sensor_{nullptr};
  sensor::Sensor *midpoint_deviation_of_the_battery_bank_sensor_{nullptr};
  sensor::Sensor *battery_current_sensor_{nullptr};
  sensor::Sensor *battery_current_2_sensor_{nullptr};
  sensor::Sensor *battery_current_3_sensor_{nullptr};
  sensor::Sensor *ac_out_voltage_sensor_{nullptr};
  sensor::Sensor *ac_out_current_sensor_{nullptr};
  sensor::Sensor *ac_out_apparent_power_sensor_{nullptr};
  sensor::Sensor *load_current_sensor_{nullptr};
  sensor::Sensor *day_number_sensor_{nullptr};
  sensor::Sensor *device_mode_sensor_{nullptr};
  sensor::Sensor *charging_mode_id_sensor_{nullptr};
  sensor::Sensor *error_code_sensor_{nullptr};
  sensor::Sensor *warning_code_sensor_{nullptr};
  sensor::Sensor *tracking_mode_id_sensor_{nullptr};
  sensor::Sensor *device_mode_id_sensor_{nullptr};
  sensor::Sensor *dc_monitor_mode_id_sensor_{nullptr};
  sensor::Sensor *off_reason_bitmask_sensor_{nullptr};
  sensor::Sensor *dc_input_voltage_sensor_{nullptr};
  sensor::Sensor *dc_input_current_sensor_{nullptr};
  sensor::Sensor *dc_input_power_sensor_{nullptr};
  text_sensor::TextSensor *charging_mode_text_sensor_{nullptr};
  text_sensor::TextSensor *error_text_sensor_{nullptr};
  text_sensor::TextSensor *warning_text_sensor_{nullptr};
  text_sensor::TextSensor *tracking_mode_text_sensor_{nullptr};
  text_sensor::TextSensor *device_mode_text_sensor_{nullptr};
  text_sensor::TextSensor *firmware_version_text_sensor_{nullptr};
  text_sensor::TextSensor *firmware_version_24bit_text_sensor_{nullptr};
  text_sensor::TextSensor *device_type_text_sensor_{nullptr};
  text_sensor::TextSensor *serial_number_text_sensor_{nullptr};
  text_sensor::TextSensor *hardware_revision_text_sensor_{nullptr};
  text_sensor::TextSensor *dc_monitor_mode_text_sensor_{nullptr};
  text_sensor::TextSensor *off_reason_text_sensor_{nullptr};

  sensor::Sensor *battery_temperature_sensor_{nullptr};
  sensor::Sensor *instantaneous_power_sensor_{nullptr};
  sensor::Sensor *consumed_amp_hours_sensor_{nullptr};
  sensor::Sensor *state_of_charge_sensor_{nullptr};
  sensor::Sensor *time_to_go_sensor_{nullptr};
  sensor::Sensor *depth_of_the_deepest_discharge_sensor_{nullptr};
  sensor::Sensor *depth_of_the_last_discharge_sensor_{nullptr};
  sensor::Sensor *depth_of_the_average_discharge_sensor_{nullptr};
  sensor::Sensor *number_of_charge_cycles_sensor_{nullptr};
  sensor::Sensor *number_of_full_discharges_sensor_{nullptr};
  sensor::Sensor *cumulative_amp_hours_drawn_sensor_{nullptr};
  sensor::Sensor *min_battery_voltage_sensor_{nullptr};
  sensor::Sensor *max_battery_voltage_sensor_{nullptr};
  sensor::Sensor *last_full_charge_sensor_{nullptr};
  sensor::Sensor *number_of_automatic_synchronizations_sensor_{nullptr};
  sensor::Sensor *number_of_low_main_voltage_alarms_sensor_{nullptr};
  sensor::Sensor *number_of_high_main_voltage_alarms_sensor_{nullptr};
  sensor::Sensor *number_of_low_auxiliary_voltage_alarms_sensor_{nullptr};
  sensor::Sensor *number_of_high_auxiliary_voltage_alarms_sensor_{nullptr};
  sensor::Sensor *min_auxiliary_battery_voltage_sensor_{nullptr};
  sensor::Sensor *max_auxiliary_battery_voltage_sensor_{nullptr};
  sensor::Sensor *amount_of_discharged_energy_sensor_{nullptr};
  sensor::Sensor *amount_of_charged_energy_sensor_{nullptr};
  text_sensor::TextSensor *alarm_condition_active_text_sensor_{nullptr};
  text_sensor::TextSensor *alarm_reason_text_sensor_{nullptr};
  text_sensor::TextSensor *model_description_text_sensor_{nullptr};

  int state_{0};            // 0 idle, 1 label, 2 value
  uint16_t hex_length_{0};  // characters of the HEX frame being received, 0 = none
  std::string hex_frame_;
  bool collect_hex_frames_{false};

  bool hex_mode_{false};
  bool hex_online_{false};
  bool hex_starting_{false};
  uint32_t hex_update_interval_{10000};
  uint32_t hex_keepalive_{20000};
  uint32_t hex_min_write_interval_{60000};
  uint32_t hex_last_start_{0};
  uint32_t hex_nvm_writes_{0};
  size_t hex_poll_index_{0};
  hex::HexClient hex_client_;
  std::vector<HexBinding *> hex_bindings_;
  // Last write time per NVM register
  std::vector<std::pair<uint16_t, uint32_t>> hex_nvm_last_write_;
  // Value of the last queued Set per register, kept until no Set of the register is pending
  std::vector<std::pair<uint16_t, int64_t>> hex_last_set_;
  void settle_set_(uint16_t id);
  // A Set failed: drops the later Sets of the register, shows the last value read and reads it again
  void set_failed_(uint16_t id);
  CallbackManager<void(const std::string &)> hex_frame_callback_;
  CallbackManager<void(uint16_t, const std::vector<uint8_t> &)> async_callback_;
  // Value of the last Async frame for on_async, reused to avoid an allocation per frame
  std::vector<uint8_t> async_value_;
  std::string label_;
  std::string value_;
  uint32_t last_rx_{0};
  uint32_t data_timeout_{0};
  uint32_t last_valid_block_{0};
  bool received_block_{false};
  bool data_timed_out_{false};
  std::vector<sensor::Sensor *> timeout_sensors_;
  std::vector<binary_sensor::BinarySensor *> timeout_binary_sensors_;
  uint32_t throttle_{0};
  uint32_t throttle_threshold_{0};

  // Throttling works per block type: the last publish time of each type
  // (identified by the hash of its first label) is tracked separately.
  static constexpr size_t MAX_BLOCK_TYPES = 4;
  // VE.Direct devices send each text block once per second
  static constexpr uint32_t BLOCK_PERIOD_MS = 1000;
  std::array<BlockThrottle, MAX_BLOCK_TYPES> block_throttles_{};
  BlockThrottle *block_throttle_{nullptr};
  uint32_t block_type_{0};
  uint32_t block_start_{0};
  bool in_block_{false};
  bool publish_block_{false};

  bool validate_checksum_{true};
  uint8_t checksum_{0};

  struct StagedNumeric {
    sensor::Sensor *sensor;
    float value;
  };
  struct StagedBinary {
    binary_sensor::BinarySensor *sensor;
    bool state;
  };
  struct StagedText {
    text_sensor::TextSensor *sensor;
    std::string state;
  };

  std::vector<StagedNumeric> staged_numerics_;
  std::vector<StagedBinary> staged_binaries_;
  std::vector<StagedText> staged_texts_;
};

}  // namespace esphome::victron
