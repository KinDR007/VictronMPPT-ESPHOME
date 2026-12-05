#include <gtest/gtest.h>

#include "../hex_platform_test.h"
#include "esphome/components/victron/button/victron_button.h"

namespace esphome::victron::testing {

TEST_F(HexPlatformTest, ButtonWritesEveryPress) {
  HexButton save;
  save.set_register(0xEB99);
  save.set_type(hex::Type::UN8);
  save.set_value(1);
  save.set_update_interval(HEX_INTERVAL_NEVER);
  this->v_.register_hex_binding(&save);
  start();
  const uint8_t value[1] = {1};
  const std::string frame = hex::encode_set(0xEB99, value, 1);

  save.press();
  run();
  EXPECT_EQ(sent(), frame);
  receive(frame);
  // The echo does not stop the same command a second time
  save.press();
  run();
  EXPECT_EQ(sent(), frame);
}

TEST_F(HexPlatformTest, ButtonIsNotPolled) {
  HexButton save;
  save.set_register(0xEB99);
  save.set_type(hex::Type::UN8);
  save.set_update_interval(HEX_INTERVAL_NEVER);
  this->v_.register_hex_binding(&save);
  start();
  run(60000);
  EXPECT_EQ(sent(), "");
}

}  // namespace esphome::victron::testing
