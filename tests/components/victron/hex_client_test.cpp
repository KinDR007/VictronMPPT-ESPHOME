#include <gtest/gtest.h>

#include <string>
#include <vector>
#include "esphome/components/victron/hex_client.h"

namespace esphome::victron::hex::testing {

static Frame frame_of(const std::string &text) {
  Frame frame;
  EXPECT_EQ(decode(text.data(), text.size(), frame), DecodeError::NONE) << text;
  return frame;
}

class VictronHexClientTest : public ::testing::Test {
 protected:
  void SetUp() override {
    this->client_.set_sender([this](const char *frame, size_t length) { this->sent_.emplace_back(frame, length); });
    this->client_.set_on_complete([this](const Request &request, const Frame *rsp) {
      this->completed_.push_back({request.tag, rsp != nullptr, rsp != nullptr ? *rsp : Frame{}});
      if (request.tag == TAG_CHAIN)
        this->client_.request(CMD_PRODUCT_ID);
    });
    this->client_.set_timeout(500);
    this->client_.set_retries(2);
  }

  void respond_(const std::string &text) { this->client_.handle_frame(frame_of(text), this->now_); }
  void tick_(uint32_t ms = 0) {
    this->now_ += ms;
    this->client_.loop(this->now_);
  }

  static constexpr uint8_t TAG_CHAIN = 9;
  struct Completed {
    uint8_t tag;
    bool answered;
    Frame response;
  };

  HexClient client_;
  std::vector<std::string> sent_;
  std::vector<Completed> completed_;
  uint32_t now_{1000};
};

TEST(VictronHexMatchTest, Rules) {
  EXPECT_TRUE(matches(CMD_GET, 0xEDF0, frame_of(":7F0ED009600DB")));
  EXPECT_FALSE(matches(CMD_GET, 0xEDF1, frame_of(":7F0ED009600DB")));
  EXPECT_FALSE(matches(CMD_SET, 0xEDF0, frame_of(":7F0ED009600DB")));
  EXPECT_TRUE(matches(CMD_SET, 0xEDF0, frame_of(":8F0ED0064000C")));
  EXPECT_TRUE(matches(CMD_PING, 0, frame_of(":51641F9")));
  EXPECT_TRUE(matches(CMD_PRODUCT_ID, 0, frame_of(":1000351")));
  EXPECT_TRUE(matches(CMD_APP_VERSION, 0, frame_of(":11641FD")));
  EXPECT_FALSE(matches(CMD_PING, 0, frame_of(":1000351")));
  // Errors and Unknown answer any request
  EXPECT_TRUE(matches(CMD_GET, 0xEDF0, frame_of(":4AAAAFD")));
  EXPECT_TRUE(matches(CMD_APP_VERSION, 0, frame_of(":303004F")));
  // Async messages answer nothing, even with the same register
  EXPECT_FALSE(matches(CMD_GET, 0x0201, frame_of(":A0102000543")));
}

TEST_F(VictronHexClientTest, OneRequestInFlight) {
  this->client_.get(0xEDF0, 1);
  this->client_.get(0xEDF1);
  tick_();
  EXPECT_EQ(this->sent_, std::vector<std::string>{":7F0ED0071\n"});
  tick_(100);
  EXPECT_EQ(this->sent_.size(), 1u);

  respond_(":7F0ED009600DB");
  ASSERT_EQ(this->completed_.size(), 1u);
  EXPECT_EQ(this->completed_[0].tag, 1);
  EXPECT_EQ(this->completed_[0].response.value()[0], 0x96);
  tick_();
  ASSERT_EQ(this->sent_.size(), 2u);
  EXPECT_EQ(this->sent_[1], ":7F1ED0070\n");
}

TEST_F(VictronHexClientTest, AsyncAndOtherRegistersDoNotComplete) {
  this->client_.get(0x0201);
  tick_();
  respond_(":A0102000543");
  respond_(":7F0ED009600DB");
  EXPECT_EQ(this->client_.pending(), 1u);
}

TEST_F(VictronHexClientTest, TimeoutRetriesThenFails) {
  this->client_.get(0xEDF0, 1);
  this->client_.get(0xEDF1);
  tick_();
  tick_(499);
  EXPECT_EQ(this->sent_.size(), 1u);
  tick_(1);
  tick_(500);
  EXPECT_EQ(this->sent_.size(), 3u);  // first attempt and two retries
  EXPECT_TRUE(this->completed_.empty());
  tick_(500);
  ASSERT_EQ(this->completed_.size(), 1u);
  EXPECT_FALSE(this->completed_[0].answered);
  EXPECT_EQ(this->client_.consecutive_failures(), 1);
  EXPECT_EQ(this->client_.failures(), 1u);
  // The next request is sent right away
  ASSERT_EQ(this->sent_.size(), 4u);
  EXPECT_EQ(this->sent_[3], ":7F1ED0070\n");

  respond_(":7F1ED00FF71");
  EXPECT_EQ(this->client_.consecutive_failures(), 0);
}

TEST_F(VictronHexClientTest, FrameErrorIsRetried) {
  this->client_.get(0xEDF0);
  tick_();
  respond_(":4AAAAFD");
  EXPECT_TRUE(this->completed_.empty());
  EXPECT_EQ(this->sent_.size(), 2u);
  respond_(":4AAAAFD");
  respond_(":4AAAAFD");
  // Out of retries: the error is the answer
  ASSERT_EQ(this->completed_.size(), 1u);
  EXPECT_EQ(this->completed_[0].response.command, RSP_ERROR);
}

// The request in flight stays, queued requests of the register are dropped
TEST_F(VictronHexClientTest, CancelKeepsTheRequestInFlight) {
  const uint8_t value[2] = {0x64, 0x00};
  this->client_.request(CMD_SET, 0xEDF0, value, 2);
  this->client_.request(CMD_SET, 0xEDF0, value, 2);
  this->client_.get(0xEDF7);
  this->client_.request(CMD_SET, 0xEDF0, value, 2);
  tick_();
  EXPECT_EQ(this->client_.cancel(CMD_SET, 0xEDF0), 2u);
  EXPECT_EQ(this->client_.pending(), 2u);
  EXPECT_TRUE(this->client_.has_pending_get(0xEDF7));
}

// Response 2 "Checksum error" of the Orion XS HEX document, example :2AAAAFF
TEST_F(VictronHexClientTest, ChecksumErrorIsRetried) {
  this->client_.get(0xEDF0);
  tick_();
  respond_(":2AAAAFF");
  EXPECT_TRUE(this->completed_.empty());
  EXPECT_EQ(this->sent_.size(), 2u);
}

TEST_F(VictronHexClientTest, UnknownCommandCompletes) {
  this->client_.request(CMD_APP_VERSION);
  tick_();
  EXPECT_EQ(this->sent_[0], ":352\n");
  respond_(":303004F");
  ASSERT_EQ(this->completed_.size(), 1u);
  EXPECT_EQ(this->completed_[0].response.command, RSP_UNKNOWN);
}

TEST_F(VictronHexClientTest, WritesBeforeReads) {
  this->client_.get(0x0001);
  tick_();  // in flight
  this->client_.get(0x0002);
  this->client_.get(0x0003);
  const uint8_t value[2] = {0x64, 0x00};
  EXPECT_TRUE(this->client_.request(CMD_SET, 0xEDF0, value, 2, 0, true));
  EXPECT_TRUE(this->client_.request(CMD_SET, 0xEDF1, value, 1, 0, true));

  respond_(":70100004D");
  tick_();
  EXPECT_EQ(this->sent_.back(), ":8F0ED0064000C\n");
  respond_(":8F0ED0064000C");
  tick_();
  EXPECT_EQ(this->sent_.back(), encode_set(0xEDF1, value, 1));
  respond_(this->sent_.back().substr(0, this->sent_.back().size() - 1));
  tick_();
  EXPECT_EQ(this->sent_.back(), encode_get(0x0002));
  respond_(":70200004C");
  tick_();
  EXPECT_EQ(this->sent_.back(), encode_get(0x0003));
}

TEST_F(VictronHexClientTest, LongValuesAreRejected) {
  const uint8_t value[5] = {};
  EXPECT_FALSE(this->client_.request(CMD_SET, 0x0100, value, 5, 0, true));
  EXPECT_TRUE(this->client_.idle());
}

TEST_F(VictronHexClientTest, DuplicateReadsCoalesce) {
  this->client_.get(0xEDF0);
  this->client_.get(0xEDF0);
  EXPECT_EQ(this->client_.pending(), 1u);
  // A read with a tag is never dropped
  this->client_.get(0xEDF0, 1);
  EXPECT_EQ(this->client_.pending(), 2u);
}

TEST_F(VictronHexClientTest, QueueLimit) {
  for (uint16_t id = 0; id < HexClient::MAX_QUEUE; id++)
    EXPECT_TRUE(this->client_.get(id));
  EXPECT_FALSE(this->client_.get(0x1000));
}

TEST_F(VictronHexClientTest, CompletionMayQueueRequests) {
  this->client_.request(CMD_PING, 0, nullptr, 0, TAG_CHAIN);
  tick_();
  respond_(":51641F9");
  tick_();
  EXPECT_EQ(this->sent_.back(), ":451\n");
}

TEST_F(VictronHexClientTest, ClearDropsEverything) {
  this->client_.get(0xEDF0);
  tick_();
  this->client_.clear();
  respond_(":7F0ED009600DB");
  tick_(1000);
  EXPECT_TRUE(this->completed_.empty());
  EXPECT_TRUE(this->client_.idle());
}

TEST(VictronHexCodecBufferTest, EncodeIntoBuffer) {
  FrameBuffer out;
  const size_t length = encode(out, CMD_PING);
  EXPECT_EQ(std::string(out.data(), length), ":154\n");
  EXPECT_EQ(out[length], '\0');
  const std::vector<uint8_t> full(MAX_PAYLOAD, 0xFF);
  EXPECT_EQ(encode(out, CMD_SET, full.data(), full.size()), MAX_FRAME_LENGTH + 1);
}

}  // namespace esphome::victron::hex::testing
