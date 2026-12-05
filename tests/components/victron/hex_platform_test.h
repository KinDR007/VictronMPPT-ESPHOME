#pragma once
// Hub in HEX-mode with fake clock for the entity platform tests
#include <string>
#include <vector>
#include "common.h"

namespace esphome::victron::testing {

inline std::string hex_register_frame(uint8_t command, uint16_t id, const std::vector<uint8_t> &value,
                                      uint8_t flags = 0) {
  std::vector<uint8_t> payload = {static_cast<uint8_t>(id & 0xFF), static_cast<uint8_t>(id >> 8), flags};
  payload.insert(payload.end(), value.begin(), value.end());
  return hex::encode(command, payload.data(), payload.size());
}

class HexPlatformTest : public ::testing::Test {
 protected:
  void SetUp() override {
    this->v_.fake_clock = true;
    this->v_.clock = 1000;
    this->v_.set_hex_mode(true);
    this->v_.set_hex_keepalive(0);
  }
  // Startup with ping and product id, then the hub is online
  void start() {
    this->v_.setup();
    this->run();
    this->receive(":51641F9\n");
    this->run();
    this->receive(hex::encode(hex::RSP_DONE, std::vector<uint8_t>{0x53, 0xA0}.data(), 2));
    this->sent();
  }
  void run(uint32_t ms = 0) {
    this->v_.clock += ms;
    this->v_.loop();
  }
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
  // Answers the poll that the next loop sends
  void answer_poll(uint16_t id, const std::vector<uint8_t> &value) {
    this->run();
    EXPECT_EQ(this->sent(), hex::encode_get(id));
    this->receive(hex_register_frame(hex::RSP_GET, id, value));
  }

  TestableVictron v_;
};

}  // namespace esphome::victron::testing
