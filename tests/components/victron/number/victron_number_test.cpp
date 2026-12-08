#include <gtest/gtest.h>

#include <cmath>
#include "../hex_platform_test.h"
#include "esphome/components/victron/number/victron_number.h"

namespace esphome::victron::testing {

class VictronNumberTest : public HexPlatformTest {
 protected:
  void SetUp() override {
    HexPlatformTest::SetUp();
    this->number_.set_register(0xEDF0);
    this->number_.set_type(hex::Type::UN16);
    this->number_.set_scale(0.1f);
    this->number_.set_nvm(true);
    this->number_.traits.set_min_value(0);
    this->number_.traits.set_max_value(15);
    this->number_.traits.set_step(0.1f);
    this->v_.register_hex_binding(&this->number_);
    this->start_();
  }
  HexNumber number_;
};

TEST_F(VictronNumberTest, UnknownBeforeTheDeviceAnswers) {
  // Not 0: the device has not reported the setting yet
  EXPECT_TRUE(std::isnan(this->number_.state));
}

TEST_F(VictronNumberTest, ShowsScaledValue) {
  answer_poll_(0xEDF0, {0x96, 0x00});
  EXPECT_FLOAT_EQ(this->number_.state, 15.0f);
}

TEST_F(VictronNumberTest, NotAvailableMarkerIsUnknownByDefault) {
  answer_poll_(0xEDF0, {0xFF, 0xFF});
  EXPECT_TRUE(std::isnan(this->number_.state));
}

TEST_F(VictronNumberTest, NotAvailableMarkerIsAValueWithAvailableAll) {
  // low_temperature_charge_current: 0xFFFF = use the maximum
  this->number_.set_available_all(true);
  answer_poll_(0xEDF0, {0xFF, 0xFF});
  EXPECT_FLOAT_EQ(this->number_.state, 6553.5f);
}

TEST_F(VictronNumberTest, WritesRawValueAndShowsEcho) {
  answer_poll_(0xEDF0, {0x96, 0x00});
  this->number_.make_call().set_value(10.0f).perform();
  // Not shown before the device confirms
  EXPECT_FLOAT_EQ(this->number_.state, 15.0f);
  run_();
  EXPECT_EQ(sent_(), ":8F0ED0064000C\n");
  receive_(":8F0ED0064000C\n");
  EXPECT_FLOAT_EQ(this->number_.state, 10.0f);
}

TEST_F(VictronNumberTest, RoundsToRawSteps) {
  answer_poll_(0xEDF0, {0x96, 0x00});
  this->number_.make_call().set_value(12.34f).perform();
  run_();
  const uint8_t raw[2] = {123, 0};
  EXPECT_EQ(sent_(), hex::encode_set(0xEDF0, raw, 2));
}

TEST_F(VictronNumberTest, OffsetIsAppliedBothWays) {
  // A Kelvin register shown in degrees Celsius
  this->number_.set_scale(0.01f);
  this->number_.set_offset(-273.15f);
  this->number_.traits.set_min_value(-40);
  this->number_.traits.set_max_value(60);
  answer_poll_(0xEDF0, {0x83, 0x72});  // 29315 = 20.00 degC
  EXPECT_NEAR(this->number_.state, 20.0f, 0.001f);
  this->number_.make_call().set_value(25.0f).perform();
  run_();
  const uint8_t raw[2] = {0x77, 0x74};  // 29815 = 25.00 degC
  EXPECT_EQ(sent_(), hex::encode_set(0xEDF0, raw, 2));
}

TEST_F(VictronNumberTest, RejectedWriteShowsOldValue) {
  answer_poll_(0xEDF0, {0x96, 0x00});
  int published = 0;
  this->number_.add_on_state_callback([&published](float) { published++; });
  this->number_.make_call().set_value(10.0f).perform();
  run_();
  sent_();
  receive_(hex_register_frame(hex::RSP_SET, 0xEDF0, {}, hex::FLAG_PARAMETER_ERROR));
  EXPECT_EQ(published, 1);
  EXPECT_FLOAT_EQ(this->number_.state, 15.0f);
}

// #290: a Set without answer shows the device value again
TEST_F(VictronNumberTest, SetTimeoutShowsOldValue) {
  answer_poll_(0xEDF0, {0x96, 0x00});
  int published = 0;
  this->number_.add_on_state_callback([&published](float) { published++; });
  this->number_.make_call().set_value(10.0f).perform();
  for (int i = 0; i < 20; i++)
    run_(500);
  EXPECT_GE(published, 1);
  EXPECT_FLOAT_EQ(this->number_.state, 15.0f);
}

}  // namespace esphome::victron::testing
