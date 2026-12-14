#include "hex_client.h"

namespace esphome::victron::hex {

bool matches(uint8_t command, uint16_t id, const Frame &response) {
  const uint8_t rsp = response.command;
  if (rsp == RSP_CHECKSUM || rsp == RSP_ERROR || rsp == RSP_UNKNOWN)
    return true;
  switch (command) {
    case CMD_GET:
    case CMD_SET:
      return rsp == command && response.length >= 3 && response.register_id() == id;
    case CMD_PING:
      return rsp == RSP_PING;
    case CMD_APP_VERSION:
    case CMD_PRODUCT_ID:
      return rsp == RSP_DONE;
    default:
      return false;
  }
}

bool HexClient::request(uint8_t command, uint16_t id, const uint8_t *value, size_t length, uint8_t tag, bool priority) {
  if (command == CMD_GET && tag == 0 && this->has_pending_get(id))
    return true;
  if (this->count_ >= MAX_QUEUE || length > sizeof(Request::value))
    return false;
  Request request;
  request.id = id;
  request.command = command;
  request.tag = tag;
  request.length = length;
  request.priority = priority;
  for (size_t i = 0; i < length; i++)
    request.value[i] = value[i];

  size_t pos = this->count_;
  if (priority) {
    // After the request in flight and the other writes, before the reads
    pos = this->in_flight_ ? 1 : 0;
    while (pos < this->count_ && this->queue_[pos].priority)
      pos++;
    for (size_t i = this->count_; i > pos; i--)
      this->queue_[i] = this->queue_[i - 1];
  }
  this->queue_[pos] = request;
  this->count_++;
  return true;
}

bool HexClient::has_pending(uint8_t command, uint16_t id) const {
  for (size_t i = 0; i < this->count_; i++) {
    if (this->queue_[i].command == command && this->queue_[i].id == id)
      return true;
  }
  return false;
}

size_t HexClient::cancel(uint8_t command, uint16_t id) {
  size_t kept = this->in_flight_ ? 1 : 0;
  const size_t first = kept;
  for (size_t i = first; i < this->count_; i++) {
    if (this->queue_[i].command == command && this->queue_[i].id == id)
      continue;
    this->queue_[kept++] = this->queue_[i];
  }
  const size_t dropped = this->count_ - kept;
  this->count_ = kept;
  return dropped;
}

void HexClient::handle_frame(const Frame &frame, uint32_t now) {
  if (!this->in_flight_)
    return;
  const Request &request = this->queue_[0];
  if (!matches(request.command, request.id, frame))
    return;
  // A frame or checksum error answers a corrupted request: send it again
  const bool frame_error = frame.command == RSP_CHECKSUM || (frame.command == RSP_ERROR && frame.word() == FRAME_ERROR);
  if (frame_error && this->attempts_ <= this->retries_) {
    this->send_(now);
    return;
  }
  this->consecutive_failures_ = 0;
  this->complete_(&frame);
}

void HexClient::loop(uint32_t now) {
  if (this->in_flight_) {
    if (now - this->sent_at_ < this->timeout_)
      return;
    if (this->attempts_ <= this->retries_) {
      this->send_(now);
      return;
    }
    if (this->consecutive_failures_ < UINT8_MAX)
      this->consecutive_failures_++;
    this->failures_++;
    this->complete_(nullptr);
  }
  if (this->count_ > 0) {
    this->attempts_ = 0;
    this->send_(now);
  }
}

void HexClient::clear() {
  this->count_ = 0;
  this->in_flight_ = false;
  this->attempts_ = 0;
  this->consecutive_failures_ = 0;
}

void HexClient::send_(uint32_t now) {
  const Request &request = this->queue_[0];
  FrameBuffer frame;
  size_t length;
  if (request.command == CMD_GET) {
    const uint8_t payload[3] = {static_cast<uint8_t>(request.id & 0xFF), static_cast<uint8_t>(request.id >> 8), 0};
    length = encode(frame, CMD_GET, payload, sizeof(payload));
  } else if (request.command == CMD_SET) {
    length = encode_set(frame, request.id, request.value.data(), request.length);
  } else {
    length = encode(frame, request.command, request.value.data(), request.length);
  }
  this->in_flight_ = true;
  this->attempts_++;
  this->sent_at_ = now;
  // 0 means "never sent"
  this->last_send_ = now == 0 ? 1 : now;
  if (this->sender_)
    this->sender_(frame.data(), length);
}

void HexClient::complete_(const Frame *response) {
  // Take the request out first: the callback may queue new requests
  const Request request = this->queue_[0];
  for (size_t i = 1; i < this->count_; i++)
    this->queue_[i - 1] = this->queue_[i];
  this->count_--;
  this->in_flight_ = false;
  this->attempts_ = 0;
  if (this->on_complete_)
    this->on_complete_(request, response);
}

}  // namespace esphome::victron::hex
