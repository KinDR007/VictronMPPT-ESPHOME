// HEX-mode of the hub: startup, polling, async messages, writes, failures.
#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <vector>
#include "common.h"
#include "smartsolar_mppt.h"

namespace esphome::victron::testing {

using hex::Type;

static std::string frame(uint8_t command, const std::vector<uint8_t> &payload) {
  return hex::encode(command, payload.data(), payload.size());
}

// Get / Set / Async response with register id, flags and value
static std::string reg(uint8_t command, uint16_t id, const std::vector<uint8_t> &value, uint8_t flags = 0) {
  std::vector<uint8_t> payload = {static_cast<uint8_t>(id & 0xFF), static_cast<uint8_t>(id >> 8), flags};
  payload.insert(payload.end(), value.begin(), value.end());
  return frame(command, payload);
}

class VictronHexTest : public ::testing::Test {
 protected:
  void SetUp() override {
    this->v_.fake_clock = true;
    this->v_.clock = 1000;
    this->v_.set_hex_mode(true);
    this->v_.set_hex_update_interval(10000);
    this->v_.set_hex_request_timeout(500);
    this->v_.set_hex_retries(2);
    this->v_.set_hex_keepalive(20000);
    this->v_.set_hex_min_write_interval(60000);
    this->v_.set_firmware_version_text_sensor(&this->fw_);
    this->v_.set_firmware_version_24bit_text_sensor(&this->fw24_);
    this->v_.set_device_type_text_sensor(&this->type_);

    this->max_current_.set_register(0xEDF0);
    this->max_current_.set_type(Type::UN16);
    this->max_current_.set_scale(0.1f);
    this->max_current_.add_on_state_callback([this](float state) { this->max_current_history_.push_back(state); });
    this->v_.register_hex_binding(&this->max_current_);
    this->v_.setup();
  }

  void run_(uint32_t ms = 0) {
    this->v_.clock += ms;
    this->v_.loop();
  }
  // Takes what the component sent since the last call
  std::string sent_() {
    std::string tx = this->v_.uart_.tx_;
    this->v_.uart_.tx_.clear();
    return tx;
  }
  void receive_(const std::string &text) {
    this->v_.uart_.inject(std::vector<uint8_t>(text.begin(), text.end()));
    while (this->v_.uart_.available() > 0)
      this->v_.loop();
  }
  // Ping and product id of a SmartSolar MPPT 75|15 with firmware 1.16
  void start_() {
    run_();
    ASSERT_EQ(sent_(), ":154\n");
    receive_(":51641F9\n");
    run_();
    std::string tx = sent_();
    ASSERT_EQ(tx.substr(0, 5), ":451\n");
    receive_(frame(hex::RSP_DONE, {0x53, 0xA0}));
    ASSERT_TRUE(this->v_.is_hex_online());
  }
  // Answers the poll of 0xEDF0 if it is the next request
  void answer_max_current_(uint16_t raw) {
    run_();
    sent_();
    receive_(reg(hex::RSP_GET, 0xEDF0, {static_cast<uint8_t>(raw & 0xFF), static_cast<uint8_t>(raw >> 8)}));
  }

  TestableVictron v_;
  text_sensor::TextSensor fw_, fw24_, type_;
  HexSensor max_current_;
  std::vector<float> max_current_history_;
};

TEST(VictronHexTextModeTest, TextModeSendsNothing) {
  TestableVictron v;
  sensor::Sensor bat_v;
  v.set_battery_voltage_sensor(&bat_v);
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  feed(v, bytes);
  v.loop();
  EXPECT_TRUE(v.uart_.tx_.empty());
  EXPECT_TRUE(bat_v.has_state());
}

TEST_F(VictronHexTest, StartupPublishesFirmwareAndProductFromHex) {
  start_();
  EXPECT_EQ(this->fw_.state, "1.16");
  EXPECT_EQ(this->type_.state, "SmartSolar MPPT 75|15");
  EXPECT_FALSE(this->fw24_.has_state());
}

TEST_F(VictronHexTest, TextModeValuesWinOverHex) {
  feed(this->v_, encode_frame(SMARTSOLAR_MPPT_FRAME));
  const std::string text_fw = this->fw_.state;
  ASSERT_TRUE(this->fw_.has_state());
  start_();
  EXPECT_EQ(this->fw_.state, text_fw);
}

TEST_F(VictronHexTest, StartupOf24BitProduct) {
  run_();
  sent_();
  receive_(frame(hex::RSP_PING, {0xFF, 0x7F}));
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0x0102));
  // Example of the Orion XS HEX document: identifier 0x00, then the version 0x0112FF
  receive_(":702010000FF120139\n");
  EXPECT_EQ(this->fw24_.state, "1.12-official");
  EXPECT_FALSE(this->fw_.has_state());
}

TEST_F(VictronHexTest, StartupOf24BitProductWithoutIdentifier) {
  run_();
  sent_();
  receive_(frame(hex::RSP_PING, {0xFF, 0x7F}));
  run_();
  sent_();
  receive_(reg(hex::RSP_GET, 0x0102, {0xFF, 0x12, 0x01}));
  EXPECT_EQ(this->fw24_.state, "1.12-official");
}

TEST_F(VictronHexTest, NoPollingBeforeStartup) {
  run_();
  EXPECT_EQ(sent_(), ":154\n");
  run_(400);
  EXPECT_EQ(sent_(), "");
}

TEST_F(VictronHexTest, StartupRetriedWhileOffline) {
  run_();
  sent_();
  run_(500);
  run_(500);
  EXPECT_EQ(sent_(), ":154\n:154\n");  // two retries of the first ping
  run_(500);
  EXPECT_FALSE(this->v_.is_hex_online());
  run_(5000);
  EXPECT_EQ(sent_(), "");
  run_(5000);
  EXPECT_EQ(sent_(), ":154\n");
}

TEST_F(VictronHexTest, PollsBoundRegisters) {
  start_();
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF0));
  receive_(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);

  run_(9000);
  EXPECT_EQ(sent_(), "");
  run_(1000);
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF0));
}

TEST_F(VictronHexTest, PerBindingInterval) {
  HexSensor fast;
  fast.set_register(0xED8D);
  fast.set_type(Type::UN16);
  fast.set_update_interval(2000);
  this->v_.register_hex_binding(&fast);
  start_();
  run_();
  sent_();
  receive_(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  run_();
  sent_();
  receive_(reg(hex::RSP_GET, 0xED8D, {0x00, 0x05}));
  run_(2000);
  EXPECT_EQ(sent_(), hex::encode_get(0xED8D));
}

TEST_F(VictronHexTest, NeverPolledBindingUpdatedByAsync) {
  HexSensor state;
  state.set_register(0x0201);
  state.set_type(Type::UN8);
  state.set_update_interval(HEX_INTERVAL_NEVER);
  this->v_.register_hex_binding(&state);
  std::vector<std::pair<uint16_t, std::vector<uint8_t>>> asyncs;
  this->v_.add_on_async_callback(
      [&asyncs](uint16_t id, const std::vector<uint8_t> &value) { asyncs.emplace_back(id, value); });

  start_();
  answer_max_current_(150);
  run_(10000);
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF0));

  receive_(":A0102000543\n");
  EXPECT_FLOAT_EQ(state.state, 5.0f);
  ASSERT_EQ(asyncs.size(), 1u);
  EXPECT_EQ(asyncs[0].first, 0x0201);
  EXPECT_EQ(asyncs[0].second, std::vector<uint8_t>{0x05});
}

// #282: without an on_async trigger the value of an Async frame is not copied
TEST_F(VictronHexTest, AsyncWithoutTriggerKeepsNoBuffer) {
  start_();
  receive_(":A0102000543\n");
  EXPECT_EQ(this->v_.async_value_.capacity(), 0u);
}

// With a trigger the value buffer is reused, later frames do not allocate
TEST_F(VictronHexTest, AsyncValueBufferIsReused) {
  std::vector<std::vector<uint8_t>> values;
  this->v_.add_on_async_callback([&values](uint16_t, const std::vector<uint8_t> &value) { values.push_back(value); });
  start_();
  receive_(":A0102000543\n");
  const uint8_t *buffer = this->v_.async_value_.data();
  ASSERT_NE(buffer, nullptr);
  receive_(reg(hex::RSP_ASYNC, 0xEDF0, {0x96, 0x00}));
  ASSERT_EQ(values.size(), 2u);
  EXPECT_EQ(values[0], std::vector<uint8_t>{0x05});
  EXPECT_EQ(values[1], (std::vector<uint8_t>{0x96, 0x00}));
  EXPECT_EQ(this->v_.async_value_.data(), buffer);
}

TEST_F(VictronHexTest, NotAvailableIsNan) {
  start_();
  answer_max_current_(0xFFFF);
  EXPECT_TRUE(std::isnan(this->max_current_.state));
}

TEST_F(VictronHexTest, UnknownRegisterStopsPolling) {
  start_();
  run_();
  sent_();
  receive_(reg(hex::RSP_GET, 0xEDF0, {}, hex::FLAG_UNKNOWN_ID));
  EXPECT_TRUE(std::isnan(this->max_current_.state));
  EXPECT_FALSE(this->max_current_.is_supported());
  run_(20000);
  EXPECT_EQ(sent_().find(hex::encode_get(0xEDF0)), std::string::npos);
}

TEST_F(VictronHexTest, WrongValueLengthIsIgnored) {
  start_();
  run_();
  sent_();
  receive_(reg(hex::RSP_GET, 0xEDF0, {0x96}));
  EXPECT_FALSE(this->max_current_.has_state());
}

TEST_F(VictronHexTest, ResponseInsideTextBlock) {
  sensor::Sensor bat_v;
  this->v_.set_battery_voltage_sensor(&bat_v);
  start_();
  run_();
  sent_();
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  const std::string rsp = reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00});
  const std::string marker = "\r\nLOAD";
  auto it = std::search(bytes.begin(), bytes.end(), marker.begin(), marker.end());
  bytes.insert(it, rsp.begin(), rsp.end());
  feed(this->v_, bytes);

  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);
  EXPECT_TRUE(bat_v.has_state());
}

// The device may hold its text output while it answers a HEX request
TEST_F(VictronHexTest, PauseBetweenLinesAfterHexRequestKeepsTheBlock) {
  sensor::Sensor bat_v;
  this->v_.set_battery_voltage_sensor(&bat_v);
  start_();
  answer_max_current_(150);
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  const std::string text(bytes.begin(), bytes.end());
  const size_t cut = text.find("\r\nV\t") + 2;
  run_(50);
  receive_(text.substr(0, cut));
  ASSERT_TRUE(this->v_.read_register(0x0100));
  run_();
  ASSERT_EQ(sent_(), hex::encode_get(0x0100));
  run_(300);
  EXPECT_TRUE(this->v_.in_block_);
  receive_(text.substr(cut));
  EXPECT_NEAR(bat_v.state, 12.45f, 0.001f);
}

TEST_F(VictronHexTest, PauseBetweenLinesWithoutHexRequestDiscardsTheBlock) {
  sensor::Sensor bat_v;
  this->v_.set_battery_voltage_sensor(&bat_v);
  start_();
  answer_max_current_(150);
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  const std::string text(bytes.begin(), bytes.end());
  const size_t cut = text.find("\r\nV\t") + 2;
  run_(50);
  receive_(text.substr(0, cut));
  run_(300);
  EXPECT_FALSE(this->v_.in_block_);
}

TEST_F(VictronHexTest, HexFrameTrigger) {
  std::vector<std::string> frames;
  this->v_.add_on_hex_frame_callback([&frames](const std::string &frame) { frames.push_back(frame); });
  receive_(":A0102000543\n:ZZ\n");
  EXPECT_EQ(frames, (std::vector<std::string>{":A0102000543", ":ZZ"}));
}

TEST_F(VictronHexTest, HexFrameTriggerInTextMode) {
  TestableVictron v;
  std::vector<std::string> frames;
  v.add_on_hex_frame_callback([&frames](const std::string &frame) { frames.push_back(frame); });
  feed(v, {':', 'A', '0', '1', '0', '2', '0', '0', '0', '5', '4', '3', '\n'});
  EXPECT_EQ(frames, std::vector<std::string>{":A0102000543"});
  EXPECT_TRUE(v.uart_.tx_.empty());
}

TEST_F(VictronHexTest, WriteIsSentBeforePolls) {
  HexSensor other;
  other.set_register(0xEDF1);
  other.set_type(Type::UN8);
  this->v_.register_hex_binding(&other);
  start_();
  run_();
  // 0xEDF0 in flight, 0xEDF1 queued
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF0));
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  receive_(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  run_();
  EXPECT_EQ(sent_(), ":8F0ED0064000C\n");
  receive_(":8F0ED0064000C\n");
  EXPECT_FLOAT_EQ(this->max_current_.state, 10.0f);
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF1));
}

TEST_F(VictronHexTest, EqualValueIsNotWritten) {
  start_();
  answer_max_current_(150);
  const size_t published = this->max_current_history_.size();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 150, true));
  run_();
  EXPECT_EQ(sent_(), "");
  // The entity shows the value again (a number reverts its slider)
  EXPECT_EQ(this->max_current_history_.size(), published + 1);
}

TEST_F(VictronHexTest, NvmWritesAreRateLimited) {
  start_();
  answer_max_current_(150);
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  run_();
  receive_(":8F0ED0064000C\n");
  sent_();

  run_(30000);
  sent_();
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, 120, true));
  run_();
  EXPECT_EQ(sent_().find(":8F0ED0"), std::string::npos);
  EXPECT_FLOAT_EQ(this->max_current_.state, 10.0f);

  run_(30000);
  sent_();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 120, true));
}

TEST_F(VictronHexTest, VolatileWritesAreNotRateLimited) {
  start_();
  EXPECT_TRUE(this->v_.write_register(0x0200, Type::UN8, 4, false));
  EXPECT_TRUE(this->v_.write_register(0x0200, Type::UN8, 1, false));
}

TEST_F(VictronHexTest, WriteOutOfTypeRangeIsRejected) {
  start_();
  EXPECT_FALSE(this->v_.write_register(0x0200, Type::UN8, 256, false));
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, -1, false));
}

TEST_F(VictronHexTest, WriteWhileOfflineIsRejected) {
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  run_();
  EXPECT_EQ(sent_(), ":154\n");
}

TEST_F(VictronHexTest, RejectedWriteRestoresLastValue) {
  start_();
  answer_max_current_(150);
  const size_t published = this->max_current_history_.size();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 2000, false));
  run_();
  EXPECT_EQ(sent_().substr(0, 7), ":8F0ED0");
  receive_(reg(hex::RSP_SET, 0xEDF0, {}, hex::FLAG_PARAMETER_ERROR));
  ASSERT_EQ(this->max_current_history_.size(), published + 1);
  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);
}

TEST_F(VictronHexTest, OfflineAfterRepeatedFailures) {
  start_();
  // Each poll of 0xEDF0 (every 10 s) times out after two retries
  int ms = 0;
  while (this->v_.is_hex_online() && ms < 60000) {
    run_(500);
    ms += 500;
  }
  EXPECT_FALSE(this->v_.is_hex_online());
  EXPECT_GE(ms, 20000);
  EXPECT_LT(ms, 25000);
  sent_();
  run_(10000);
  EXPECT_EQ(sent_(), ":154\n");
}

TEST_F(VictronHexTest, OfflineMakesHexValuesUnknown) {
  start_();
  answer_max_current_(150);
  ASSERT_FLOAT_EQ(this->max_current_.state, 15.0f);
  int ms = 0;
  while (this->v_.is_hex_online() && ms < 60000) {
    run_(500);
    ms += 500;
  }
  ASSERT_FALSE(this->v_.is_hex_online());
  // The last value is not shown as current while the device does not answer
  EXPECT_TRUE(std::isnan(this->max_current_.state));
}

TEST_F(VictronHexTest, NotSupportedRegisterStopsPolling) {
  start_();
  run_();
  sent_();
  receive_(reg(hex::RSP_GET, 0xEDF0, {}, hex::FLAG_NOT_SUPPORTED));
  EXPECT_FALSE(this->max_current_.is_supported());
  run_(20000);
  EXPECT_EQ(sent_().find(hex::encode_get(0xEDF0)), std::string::npos);
}

TEST_F(VictronHexTest, NvmWriteRejectedByFullQueueIsNotRateLimited) {
  start_();
  std::vector<uint16_t> queued;
  for (uint16_t id = 0x0200; id < 0x0220; id++) {
    if (!this->v_.write_register(id, Type::UN8, 1, false))
      break;
    queued.push_back(id);
  }
  ASSERT_FALSE(queued.empty());
  // Queue full: rejected without writing
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  for (uint16_t id : queued) {
    run_();
    sent_();
    receive_(reg(hex::RSP_SET, id, {0x01}));
  }
  // Nothing was written, so min_write_interval does not apply
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
}

// #290: an update_interval never binding may hold an old value: the same value is written again
TEST_F(VictronHexTest, NeverBindingWritesTheSameValueAgain) {
  HexSensor setting;
  setting.set_register(0x2210);
  setting.set_type(Type::UN16);
  setting.set_update_interval(HEX_INTERVAL_NEVER);
  this->v_.register_hex_binding(&setting);
  start_();
  answer_max_current_(150);
  EXPECT_TRUE(this->v_.write_register(0x2210, Type::UN16, 1050, false));
  run_();
  sent_();
  receive_(reg(hex::RSP_SET, 0x2210, {0x1A, 0x04}));
  EXPECT_TRUE(this->v_.write_register(0x2210, Type::UN16, 1050, false));
  run_();
  EXPECT_NE(sent_().find(":81022"), std::string::npos);  // Set of 0x2210, little endian
}

// victron.set_register without an entity writes the same value again: the device may have been
// changed meanwhile (VictronConnect, restart), only min_write_interval protects the flash
TEST_F(VictronHexTest, UnboundNvmSameValueIsWrittenAgain) {
  start_();
  EXPECT_TRUE(this->v_.write_register(0xEDF7, Type::UN16, 1440, true));
  run_();
  sent_();
  receive_(reg(hex::RSP_SET, 0xEDF7, {0xA0, 0x05}));
  run_(61000);
  sent_();
  // The poll of 0xEDF0 that is due now
  receive_(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  EXPECT_TRUE(this->v_.write_register(0xEDF7, Type::UN16, 1440, true));
  run_();
  EXPECT_NE(sent_().find(":8F7ED"), std::string::npos);
}

// A failed Set drops the later Sets of the register: they started from it
TEST_F(VictronHexTest, FailedSetDropsTheLaterSets) {
  start_();
  answer_max_current_(150);
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, false));
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 120, false));
  run_();
  sent_();
  receive_(reg(hex::RSP_SET, 0xEDF0, {}, hex::FLAG_PARAMETER_ERROR));
  EXPECT_EQ(this->v_.expected_raw(0xEDF0, 150), 150);
  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF0));
}

// The device may apply a Set whose answer is lost: the register is read again
TEST_F(VictronHexTest, TimedOutSetReadsTheRegisterAgain) {
  start_();
  answer_max_current_(150);
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, false));
  bool get_sent = false;
  for (int i = 0; i < 10 && !get_sent; i++) {
    run_(500);
    get_sent = sent_().find(hex::encode_get(0xEDF0)) != std::string::npos;
  }
  ASSERT_TRUE(get_sent);
  ASSERT_TRUE(this->v_.is_hex_online());
  receive_(reg(hex::RSP_GET, 0xEDF0, {0x64, 0x00}));
  EXPECT_FLOAT_EQ(this->max_current_.state, 10.0f);
  // The old value can be written back
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 150, false));
  run_();
  const uint8_t old_value[2] = {0x96, 0x00};
  EXPECT_EQ(sent_(), hex::encode_set(0xEDF0, old_value, 2));
}

// An error frame has no register, the Set failed all the same
TEST_F(VictronHexTest, ErrorFrameToSetIsAFailedWrite) {
  start_();
  answer_max_current_(150);
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, false));
  run_();
  sent_();
  const size_t published = this->max_current_history_.size();
  receive_(frame(hex::RSP_ERROR, {0x00, 0x00}));
  ASSERT_EQ(this->max_current_history_.size(), published + 1);
  EXPECT_FLOAT_EQ(this->max_current_history_.back(), 15.0f);
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0xEDF0));
}

// Writing the value of a queued Set again keeps the entity waiting for the echo
TEST_F(VictronHexTest, QueuedValueWrittenAgainIsNotRepublished) {
  start_();
  answer_max_current_(150);
  const size_t published = this->max_current_history_.size();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, false));
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, false));
  EXPECT_EQ(this->max_current_history_.size(), published);
}

TEST_F(VictronHexTest, KeepalivePing) {
  start_();
  answer_max_current_(150);
  this->v_.set_hex_update_interval(60000);
  run_(19000);
  EXPECT_EQ(sent_(), "");
  run_(1000);
  EXPECT_EQ(sent_(), ":154\n");
}

TEST_F(VictronHexTest, ReadRegisterAction) {
  start_();
  answer_max_current_(150);
  EXPECT_TRUE(this->v_.read_register(0x0100));
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0x0100));
}

TEST(VictronHexBindingTest, TextSensorOptionsAndStrings) {
  HexTextSensor mode;
  mode.set_type(Type::UN8);
  mode.add_option(1, "On");
  mode.add_option(4, "Off");
  const uint8_t on[1] = {1};
  mode.handle_value(on, 1);
  EXPECT_EQ(mode.state, "On");
  const uint8_t other[1] = {7};
  mode.handle_value(other, 1);
  EXPECT_EQ(mode.state, "7");

  HexTextSensor name;
  name.set_type(Type::STRING);
  const uint8_t text[6] = {'M', 'P', 'P', 'T', 0, 0};
  name.handle_value(text, sizeof(text));
  EXPECT_EQ(name.state, "MPPT");
  // #290: zero ended, anything after the first NUL is not part of the text
  const uint8_t padded[8] = {'B', 'M', 'V', 0, 'x', 'y', 0, 0};
  name.handle_value(padded, sizeof(padded));
  EXPECT_EQ(name.state, "BMV");
}

// The same bits as the select of the preset: load_output_control with the lighting timer bit
TEST(VictronHexBindingTest, TextSensorMask) {
  HexTextSensor load;
  load.set_type(Type::UN8);
  load.set_mask(0x0F);
  load.add_option(4, "On");
  const uint8_t with_timer[1] = {0x84};
  load.handle_value(with_timer, 1);
  EXPECT_EQ(load.state, "On");
  const uint8_t other[1] = {0x87};
  load.handle_value(other, 1);
  EXPECT_EQ(load.state, "7");
}

TEST(VictronHexBindingTest, BinarySensorBitmask) {
  HexBinarySensor no_input;
  no_input.set_type(Type::UN32);
  no_input.set_bitmask(0x00000001);
  const uint8_t bit0[4] = {0x01, 0, 0, 0};
  const uint8_t bit1[4] = {0x02, 0, 0, 0};
  no_input.handle_value(bit0, 4);
  EXPECT_TRUE(no_input.state);
  no_input.handle_value(bit1, 4);
  EXPECT_FALSE(no_input.state);

  HexBinarySensor any;
  any.set_type(Type::UN8);
  any.handle_value(bit1, 1);
  EXPECT_TRUE(any.state);
}

TEST(VictronHexBindingTest, SignedSensorWithScale) {
  HexSensor current;
  current.set_type(Type::SN32);
  current.set_scale(0.001f);
  const uint8_t minus_one_amp[4] = {0x18, 0xFC, 0xFF, 0xFF};
  current.handle_value(minus_one_amp, 4);
  EXPECT_FLOAT_EQ(current.state, -1.0f);
}

TEST(VictronHexBindingTest, KelvinSensorWithOffset) {
  HexSensor temperature;
  temperature.set_type(Type::UN16);
  temperature.set_scale(0.01f);
  temperature.set_offset(-273.15f);
  const uint8_t twenty_degrees[2] = {0x83, 0x72};  // 29315 = 293.15 K
  temperature.handle_value(twenty_degrees, 2);
  EXPECT_NEAR(temperature.state, 20.0f, 0.001f);
  const uint8_t not_available[2] = {0xFF, 0xFF};
  temperature.handle_value(not_available, 2);
  EXPECT_TRUE(std::isnan(temperature.state));
}

TEST(VictronHexBindingTest, SensorShowsNotAvailableMarkerWhenItIsAValue) {
  HexSensor limit;
  limit.set_type(Type::UN16);
  limit.set_scale(0.1f);
  const uint8_t all_bits[2] = {0xFF, 0xFF};
  limit.handle_value(all_bits, 2);
  EXPECT_TRUE(std::isnan(limit.state));
  limit.set_available_all(true);
  limit.handle_value(all_bits, 2);
  EXPECT_FLOAT_EQ(limit.state, 6553.5f);
}

}  // namespace esphome::victron::testing
