#include <gtest/gtest.h>

#include "../hex_platform_test.h"
#include "esphome/components/victron/select/victron_select.h"

namespace esphome::victron::testing {

class VictronSelectTest : public HexPlatformTest {
 protected:
  void SetUp() override {
    HexPlatformTest::SetUp();
    this->select_.set_register(0x0200);
    this->select_.set_type(hex::Type::UN8);
    this->select_.traits.set_options({"On", "Off"});
    this->select_.set_values({1, 4});
    this->v_.register_hex_binding(&this->select_);
    this->start_();
  }
  HexSelect select_;
};

TEST_F(VictronSelectTest, MaskIgnoresReservedBitsWhenReading) {
  // load_output_control: bit 7 is the lighting timer, the lower 4 bits are the mode
  this->select_.set_mask(0x0F);
  answer_poll_(0x0200, {0x84});
  EXPECT_EQ(std::string(this->select_.current_option()), "Off");
}

TEST_F(VictronSelectTest, MaskKeepsReservedBitsWhenWriting) {
  this->select_.set_mask(0x0F);
  answer_poll_(0x0200, {0x84});
  this->select_.make_call().set_option("On").perform();
  run_();
  const uint8_t raw[1] = {0x81};
  EXPECT_EQ(sent_(), hex::encode_set(0x0200, raw, 1));
}

TEST_F(VictronSelectTest, MaskNeedsValue) {
  // The reserved bits are not known before the first read: writing would clear them
  this->select_.set_mask(0x0F);
  this->select_.make_call().set_option("On").perform();
  run_();
  EXPECT_EQ(sent_().find(":8"), std::string::npos);  // no Set
}

TEST_F(VictronSelectTest, MaskNeedsAnAvailableValue) {
  // un16 0xFFFF "not available" would set the reserved bits; un8 has no such marker
  this->select_.set_type(hex::Type::UN16);
  this->select_.set_mask(0x0F);
  answer_poll_(0x0200, {0xFF, 0xFF});
  this->select_.make_call().set_option("On").perform();
  run_();
  EXPECT_EQ(sent_().find(":8"), std::string::npos);  // no Set
}

TEST_F(VictronSelectTest, WithoutMaskWritesBeforeTheFirstRead) {
  this->select_.make_call().set_option("On").perform();
  run_();
  const uint8_t raw[1] = {1};
  EXPECT_NE(sent_().find(hex::encode_set(0x0200, raw, 1)), std::string::npos);
}

TEST_F(VictronSelectTest, WithoutMaskAReservedBitKeepsTheLastOption) {
  answer_poll_(0x0200, {0x04});
  receive_(hex_register_frame(hex::RSP_ASYNC, 0x0200, {0x84}));
  EXPECT_EQ(std::string(this->select_.current_option()), "Off");
}

TEST_F(VictronSelectTest, ShowsLabel) {
  answer_poll_(0x0200, {0x04});
  EXPECT_EQ(std::string(this->select_.current_option()), "Off");
}

TEST_F(VictronSelectTest, WritesRawValueOfOption) {
  answer_poll_(0x0200, {0x04});
  this->select_.make_call().set_option("On").perform();
  run_();
  const uint8_t raw[1] = {1};
  EXPECT_EQ(sent_(), hex::encode_set(0x0200, raw, 1));
}

TEST_F(VictronSelectTest, UnknownValueKeepsState) {
  answer_poll_(0x0200, {0x04});
  receive_(hex_register_frame(hex::RSP_ASYNC, 0x0200, {0x07}));
  EXPECT_EQ(std::string(this->select_.current_option()), "Off");
}

// Labels longer than the small string buffer are shown after a poll and an Async message (#283).
// This checks the behaviour only: publishing by index and the older copy via at() give the same
// state, so the test does not show whether the copy of the label is avoided.
TEST_F(VictronSelectTest, LongLabelsArePublished) {
  this->select_.traits.set_options({"Auto (BatteryLife)", "Automatic energy selector"});
  this->select_.set_values({1, 7});
  answer_poll_(0x0200, {0x07});
  EXPECT_EQ(std::string(this->select_.current_option()), "Automatic energy selector");
  receive_(hex_register_frame(hex::RSP_ASYNC, 0x0200, {0x01}));
  EXPECT_EQ(std::string(this->select_.current_option()), "Auto (BatteryLife)");
}

}  // namespace esphome::victron::testing
