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

}  // namespace esphome::victron::testing
