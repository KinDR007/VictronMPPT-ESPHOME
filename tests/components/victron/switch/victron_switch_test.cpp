#include <gtest/gtest.h>

#include "../hex_platform_test.h"
#include "esphome/components/victron/switch/victron_switch.h"

namespace esphome::victron::testing {

class VictronSwitchTest : public HexPlatformTest {
 protected:
  void add_(HexSwitch &sw, uint16_t id, hex::Type type) {
    sw.set_register(id);
    sw.set_type(type);
    this->v_.register_hex_binding(&sw);
  }
};

TEST_F(VictronSwitchTest, OnOffValues) {
  HexSwitch charger;
  charger.set_on_value(1);
  charger.set_off_value(4);
  add_(charger, 0x0200, hex::Type::UN8);
  start_();
  answer_poll_(0x0200, {0x01});
  EXPECT_TRUE(charger.state);

  charger.turn_off();
  // The state follows the device, not the request
  EXPECT_TRUE(charger.state);
  run_();
  const uint8_t off[1] = {4};
  EXPECT_EQ(sent_(), hex::encode_set(0x0200, off, 1));
  receive_(hex_register_frame(hex::RSP_SET, 0x0200, {0x04}));
  EXPECT_FALSE(charger.state);
}

TEST_F(VictronSwitchTest, BitmaskKeepsOtherBits) {
  HexSwitch remote;
  remote.set_bitmask(0x02);
  add_(remote, 0x0202, hex::Type::UN32);
  start_();
  answer_poll_(0x0202, {0x01, 0x00, 0x00, 0x00});
  EXPECT_FALSE(remote.state);
  remote.turn_on();
  run_();
  const uint8_t value[4] = {0x03, 0x00, 0x00, 0x00};
  EXPECT_EQ(sent_(), hex::encode_set(0x0202, value, 4));
}

TEST_F(VictronSwitchTest, BitmaskNeedsValue) {
  HexSwitch remote;
  remote.set_bitmask(0x02);
  remote.set_update_interval(HEX_INTERVAL_NEVER);
  add_(remote, 0x0202, hex::Type::UN32);
  start_();
  remote.turn_on();
  run_();
  EXPECT_EQ(sent_(), "");
}

// #290: two bitmask switches of one register toggled before the first echo
TEST_F(VictronSwitchTest, BitmaskSwitchesKeepEachOthersBits) {
  HexSwitch a, b;
  a.set_bitmask(0x01);
  b.set_bitmask(0x02);
  add_(a, 0x0202, hex::Type::UN32);
  add_(b, 0x0202, hex::Type::UN32);
  start_();
  answer_poll_(0x0202, {0x00, 0x00, 0x00, 0x00});
  a.turn_on();
  b.turn_on();
  run_();
  const uint8_t first[4] = {0x01, 0x00, 0x00, 0x00};
  EXPECT_EQ(sent_(), hex::encode_set(0x0202, first, 4));
  receive_(hex_register_frame(hex::RSP_SET, 0x0202, {0x01, 0x00, 0x00, 0x00}));
  run_();
  const uint8_t both[4] = {0x03, 0x00, 0x00, 0x00};
  EXPECT_EQ(sent_(), hex::encode_set(0x0202, both, 4));
}

// A failed write of one bitmask switch does not reach the device with the next one
TEST_F(VictronSwitchTest, FailedBitmaskWriteIsNotCarriedByTheNext) {
  HexSwitch a, b;
  a.set_bitmask(0x01);
  b.set_bitmask(0x02);
  add_(a, 0x0202, hex::Type::UN32);
  add_(b, 0x0202, hex::Type::UN32);
  start_();
  answer_poll_(0x0202, {0x00, 0x00, 0x00, 0x00});
  a.turn_on();
  b.turn_on();
  run_();
  const uint8_t first[4] = {0x01, 0x00, 0x00, 0x00};
  EXPECT_EQ(sent_(), hex::encode_set(0x0202, first, 4));
  receive_(hex_register_frame(hex::RSP_SET, 0x0202, {}, hex::FLAG_PARAMETER_ERROR));
  EXPECT_FALSE(a.state);
  EXPECT_FALSE(b.state);
  // Not the Set of 0x03: the register is read again
  run_();
  EXPECT_EQ(sent_(), hex::encode_get(0x0202));
}

// #290: off -> on -> off before the echo arrives ends off
TEST_F(VictronSwitchTest, QuickToggleIsNotLost) {
  HexSwitch load;
  load.set_on_value(4);
  load.set_off_value(0);
  add_(load, 0xEDAB, hex::Type::UN8);
  start_();
  answer_poll_(0xEDAB, {0x00});
  load.turn_on();
  load.turn_off();
  run_();
  const uint8_t on[1] = {4};
  EXPECT_EQ(sent_(), hex::encode_set(0xEDAB, on, 1));
  receive_(hex_register_frame(hex::RSP_SET, 0xEDAB, {0x04}));
  run_();
  const uint8_t off[1] = {0};
  EXPECT_EQ(sent_(), hex::encode_set(0xEDAB, off, 1));
}

}  // namespace esphome::victron::testing
