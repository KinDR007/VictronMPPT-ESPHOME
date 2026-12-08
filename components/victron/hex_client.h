#pragma once

// VE.Direct HEX request queue: one request in flight, response matching,
// timeout and retry. Free of ESPHome dependencies; time is passed in.
// Mirrors tools/vedirect_hex/transport.py (HexClient, matches).
// The queue is a fixed array and the callbacks are set once, so no heap is
// used after setup.

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include "hex_codec.h"

namespace esphome::victron::hex {

// True if `response` answers a request with `command` (and register `id`)
bool matches(uint8_t command, uint16_t id, const Frame &response);

struct Request {
  uint16_t id{0};
  uint8_t command{0};
  // Chosen by the caller to recognise the request when it completes, 0 = none
  uint8_t tag{0};
  uint8_t length{0};
  bool priority{false};
  // Set values of numeric registers, at most 4 bytes
  std::array<uint8_t, 4> value{};
};

class HexClient {
 public:
  static constexpr size_t MAX_QUEUE = 8;

  // Called with every frame to send, NUL terminated
  void set_sender(std::function<void(const char *frame, size_t length)> &&sender) { this->sender_ = std::move(sender); }
  // Called when a request completes: with the response, or nullptr when all attempts timed out
  void set_on_complete(std::function<void(const Request &request, const Frame *response)> &&on_complete) {
    this->on_complete_ = std::move(on_complete);
  }
  void set_timeout(uint32_t timeout) { this->timeout_ = timeout; }
  void set_retries(uint8_t retries) { this->retries_ = retries; }

  // Writes (priority) are sent before reads. A Get without tag for a register
  // already queued or in flight is coalesced. False if the queue is full or
  // the value is longer than 4 bytes.
  bool request(uint8_t command, uint16_t id = 0, const uint8_t *value = nullptr, size_t length = 0, uint8_t tag = 0,
               bool priority = false);
  bool get(uint16_t id, uint8_t tag = 0) { return this->request(CMD_GET, id, nullptr, 0, tag); }

  // Feeds every received frame; completes the request in flight if it matches
  void handle_frame(const Frame &frame, uint32_t now);
  // Sends the next request and handles timeouts
  void loop(uint32_t now);
  // Drops all requests without completing them, resets the failure count
  void clear();

  bool idle() const { return this->count_ == 0; }
  size_t pending() const { return this->count_; }
  bool has_pending_get(uint16_t id) const { return this->has_pending(CMD_GET, id); }
  // A request with this command and register is queued or in flight
  bool has_pending(uint8_t command, uint16_t id) const;
  // Drops the queued requests of a register that are not in flight; returns how many
  size_t cancel(uint8_t command, uint16_t id);
  // Time of the last frame sent, 0 before the first one
  uint32_t last_send() const { return this->last_send_; }
  uint8_t consecutive_failures() const { return this->consecutive_failures_; }
  uint32_t failures() const { return this->failures_; }

 protected:
  void send_(uint32_t now);
  void complete_(const Frame *response);

  std::function<void(const char *, size_t)> sender_;
  std::function<void(const Request &, const Frame *)> on_complete_;
  // queue_[0] is the next request or the one in flight
  std::array<Request, MAX_QUEUE> queue_{};
  uint32_t timeout_{500};
  uint32_t sent_at_{0};
  uint32_t last_send_{0};
  uint32_t failures_{0};
  uint8_t count_{0};
  uint8_t retries_{2};
  uint8_t attempts_{0};
  uint8_t consecutive_failures_{0};
  bool in_flight_{false};
};

}  // namespace esphome::victron::hex
