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

  void run(uint32_t ms = 0) {
    this->v_.clock += ms;
    this->v_.loop();
  }
  // Takes what the component sent since the last call
  std::string sent() {
    std::string tx = this->v_.uart_.tx_;
    this->v_.uart_.tx_.clear();
    return tx;
  }
  void receive(const std::string &text) {
    this->v_.uart_.inject(std::vector<uint8_t>(text.begin(), text.end()));
    while (this->v_.uart_.available() > 0)
      this->v_.loop();
  }
  // Ping and product id of a SmartSolar MPPT 75|15 with firmware 1.16
  void start() {
    run();
    ASSERT_EQ(sent(), ":154\n");
    receive(":51641F9\n");
    run();
    std::string tx = sent();
    ASSERT_EQ(tx.substr(0, 5), ":451\n");
    receive(frame(hex::RSP_DONE, {0x53, 0xA0}));
    ASSERT_TRUE(this->v_.is_hex_online());
  }
  // Answers the poll of 0xEDF0 if it is the next request
  void answer_max_current(uint16_t raw) {
    run();
    sent();
    receive(reg(hex::RSP_GET, 0xEDF0, {static_cast<uint8_t>(raw & 0xFF), static_cast<uint8_t>(raw >> 8)}));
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
  start();
  EXPECT_EQ(this->fw_.state, "1.16");
  EXPECT_EQ(this->type_.state, "SmartSolar MPPT 75|15");
  EXPECT_FALSE(this->fw24_.has_state());
}

TEST_F(VictronHexTest, TextModeValuesWinOverHex) {
  feed(this->v_, encode_frame(SMARTSOLAR_MPPT_FRAME));
  const std::string text_fw = this->fw_.state;
  ASSERT_TRUE(this->fw_.has_state());
  start();
  EXPECT_EQ(this->fw_.state, text_fw);
}

TEST_F(VictronHexTest, StartupOf24BitProduct) {
  run();
  sent();
  receive(frame(hex::RSP_PING, {0xFF, 0x7F}));
  run();
  EXPECT_EQ(sent(), hex::encode_get(0x0102));
  receive(reg(hex::RSP_GET, 0x0102, {0xFF, 0x12, 0x01}));
  EXPECT_EQ(this->fw24_.state, "01.12-official");
  EXPECT_FALSE(this->fw_.has_state());
}

TEST_F(VictronHexTest, NoPollingBeforeStartup) {
  run();
  EXPECT_EQ(sent(), ":154\n");
  run(400);
  EXPECT_EQ(sent(), "");
}

TEST_F(VictronHexTest, StartupRetriedWhileOffline) {
  run();
  sent();
  run(500);
  run(500);
  EXPECT_EQ(sent(), ":154\n:154\n");  // two retries of the first ping
  run(500);
  EXPECT_FALSE(this->v_.is_hex_online());
  run(5000);
  EXPECT_EQ(sent(), "");
  run(5000);
  EXPECT_EQ(sent(), ":154\n");
}

TEST_F(VictronHexTest, PollsBoundRegisters) {
  start();
  run();
  EXPECT_EQ(sent(), hex::encode_get(0xEDF0));
  receive(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);

  run(9000);
  EXPECT_EQ(sent(), "");
  run(1000);
  EXPECT_EQ(sent(), hex::encode_get(0xEDF0));
}

TEST_F(VictronHexTest, PerBindingInterval) {
  HexSensor fast;
  fast.set_register(0xED8D);
  fast.set_type(Type::UN16);
  fast.set_update_interval(2000);
  this->v_.register_hex_binding(&fast);
  start();
  run();
  sent();
  receive(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  run();
  sent();
  receive(reg(hex::RSP_GET, 0xED8D, {0x00, 0x05}));
  run(2000);
  EXPECT_EQ(sent(), hex::encode_get(0xED8D));
}

TEST_F(VictronHexTest, NeverPolledBindingUpdatedByAsync) {
  HexSensor state;
  state.set_register(0x0201);
  state.set_type(Type::UN8);
  state.set_update_interval(HEX_INTERVAL_NEVER);
  this->v_.register_hex_binding(&state);
  std::vector<std::pair<uint16_t, std::vector<uint8_t>>> asyncs;
  this->v_.add_on_async_callback(
      [&asyncs](uint16_t id, std::vector<uint8_t> value) { asyncs.emplace_back(id, std::move(value)); });

  start();
  answer_max_current(150);
  run(10000);
  EXPECT_EQ(sent(), hex::encode_get(0xEDF0));

  receive(":A0102000543\n");
  EXPECT_FLOAT_EQ(state.state, 5.0f);
  ASSERT_EQ(asyncs.size(), 1u);
  EXPECT_EQ(asyncs[0].first, 0x0201);
  EXPECT_EQ(asyncs[0].second, std::vector<uint8_t>{0x05});
}

TEST_F(VictronHexTest, NotAvailableIsNan) {
  start();
  answer_max_current(0xFFFF);
  EXPECT_TRUE(std::isnan(this->max_current_.state));
}

TEST_F(VictronHexTest, UnknownRegisterStopsPolling) {
  start();
  run();
  sent();
  receive(reg(hex::RSP_GET, 0xEDF0, {}, hex::FLAG_UNKNOWN_ID));
  EXPECT_TRUE(std::isnan(this->max_current_.state));
  EXPECT_FALSE(this->max_current_.is_supported());
  run(20000);
  EXPECT_EQ(sent().find(hex::encode_get(0xEDF0)), std::string::npos);
}

TEST_F(VictronHexTest, WrongValueLengthIsIgnored) {
  start();
  run();
  sent();
  receive(reg(hex::RSP_GET, 0xEDF0, {0x96}));
  EXPECT_FALSE(this->max_current_.has_state());
}

TEST_F(VictronHexTest, ResponseInsideTextBlock) {
  sensor::Sensor bat_v;
  this->v_.set_battery_voltage_sensor(&bat_v);
  start();
  run();
  sent();
  auto bytes = encode_frame(SMARTSOLAR_MPPT_FRAME);
  const std::string rsp = reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00});
  const std::string marker = "\r\nLOAD";
  auto it = std::search(bytes.begin(), bytes.end(), marker.begin(), marker.end());
  bytes.insert(it, rsp.begin(), rsp.end());
  feed(this->v_, bytes);

  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);
  EXPECT_TRUE(bat_v.has_state());
}

TEST_F(VictronHexTest, HexFrameTrigger) {
  std::vector<std::string> frames;
  this->v_.add_on_hex_frame_callback([&frames](std::string frame) { frames.push_back(std::move(frame)); });
  receive(":A0102000543\n:ZZ\n");
  EXPECT_EQ(frames, (std::vector<std::string>{":A0102000543", ":ZZ"}));
}

TEST_F(VictronHexTest, HexFrameTriggerInTextMode) {
  TestableVictron v;
  std::vector<std::string> frames;
  v.add_on_hex_frame_callback([&frames](std::string frame) { frames.push_back(std::move(frame)); });
  feed(v, {':', 'A', '0', '1', '0', '2', '0', '0', '0', '5', '4', '3', '\n'});
  EXPECT_EQ(frames, std::vector<std::string>{":A0102000543"});
  EXPECT_TRUE(v.uart_.tx_.empty());
}

TEST_F(VictronHexTest, WriteIsSentBeforePolls) {
  HexSensor other;
  other.set_register(0xEDF1);
  other.set_type(Type::UN8);
  this->v_.register_hex_binding(&other);
  start();
  run();
  // 0xEDF0 in flight, 0xEDF1 queued
  EXPECT_EQ(sent(), hex::encode_get(0xEDF0));
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  receive(reg(hex::RSP_GET, 0xEDF0, {0x96, 0x00}));
  run();
  EXPECT_EQ(sent(), ":8F0ED0064000C\n");
  receive(":8F0ED0064000C\n");
  EXPECT_FLOAT_EQ(this->max_current_.state, 10.0f);
  run();
  EXPECT_EQ(sent(), hex::encode_get(0xEDF1));
}

TEST_F(VictronHexTest, EqualValueIsNotWritten) {
  start();
  answer_max_current(150);
  const size_t published = this->max_current_history_.size();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 150, true));
  run();
  EXPECT_EQ(sent(), "");
  // The entity shows the value again (a number reverts its slider)
  EXPECT_EQ(this->max_current_history_.size(), published + 1);
}

TEST_F(VictronHexTest, NvmWritesAreRateLimited) {
  start();
  answer_max_current(150);
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  run();
  receive(":8F0ED0064000C\n");
  sent();

  run(30000);
  sent();
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, 120, true));
  run();
  EXPECT_EQ(sent().find(":8F0ED0"), std::string::npos);
  EXPECT_FLOAT_EQ(this->max_current_.state, 10.0f);

  run(30000);
  sent();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 120, true));
}

TEST_F(VictronHexTest, VolatileWritesAreNotRateLimited) {
  start();
  EXPECT_TRUE(this->v_.write_register(0x0200, Type::UN8, 4, false));
  EXPECT_TRUE(this->v_.write_register(0x0200, Type::UN8, 1, false));
}

TEST_F(VictronHexTest, WriteOutOfTypeRangeIsRejected) {
  start();
  EXPECT_FALSE(this->v_.write_register(0x0200, Type::UN8, 256, false));
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, -1, false));
}

TEST_F(VictronHexTest, WriteWhileOfflineIsRejected) {
  EXPECT_FALSE(this->v_.write_register(0xEDF0, Type::UN16, 100, true));
  run();
  EXPECT_EQ(sent(), ":154\n");
}

TEST_F(VictronHexTest, RejectedWriteRestoresLastValue) {
  start();
  answer_max_current(150);
  const size_t published = this->max_current_history_.size();
  EXPECT_TRUE(this->v_.write_register(0xEDF0, Type::UN16, 2000, false));
  run();
  EXPECT_EQ(sent().substr(0, 7), ":8F0ED0");
  receive(reg(hex::RSP_SET, 0xEDF0, {}, hex::FLAG_PARAMETER_ERROR));
  ASSERT_EQ(this->max_current_history_.size(), published + 1);
  EXPECT_FLOAT_EQ(this->max_current_.state, 15.0f);
}

TEST_F(VictronHexTest, OfflineAfterRepeatedFailures) {
  start();
  // Each poll of 0xEDF0 (every 10 s) times out after two retries
  int ms = 0;
  while (this->v_.is_hex_online() && ms < 60000) {
    run(500);
    ms += 500;
  }
  EXPECT_FALSE(this->v_.is_hex_online());
  EXPECT_GE(ms, 20000);
  EXPECT_LT(ms, 25000);
  sent();
  run(10000);
  EXPECT_EQ(sent(), ":154\n");
}

TEST_F(VictronHexTest, KeepalivePing) {
  start();
  answer_max_current(150);
  this->v_.set_hex_update_interval(60000);
  run(19000);
  EXPECT_EQ(sent(), "");
  run(1000);
  EXPECT_EQ(sent(), ":154\n");
}

TEST_F(VictronHexTest, ReadRegisterAction) {
  start();
  answer_max_current(150);
  EXPECT_TRUE(this->v_.read_register(0x0100));
  run();
  EXPECT_EQ(sent(), hex::encode_get(0x0100));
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

}  // namespace esphome::victron::testing
