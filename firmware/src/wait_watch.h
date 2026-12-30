// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Notes the longest unbroken wait for incoming bytes.
//
// The MQTT library gives up on a packet when no byte has arrived for its socket timeout, and then
// carries on as if nothing had happened, with the stream out of step. The caller cannot see that
// from the library's return value, and how long the call took does not tell either: a large report
// that arrives slowly but steadily is fine. The longest single wait does tell.
//
// Plain C++ so that the PC tests can use it.
#ifndef WAIT_WATCH_H
#define WAIT_WATCH_H
#include <stdint.h>

class WaitWatch {
 public:
  void reset() { from_ = 0; longest_ = 0; }
  // Call on every look at the socket: had_bytes says whether anything was there to read.
  void note(bool had_bytes, uint32_t now_ms) {
    if (had_bytes) { from_ = 0; return; }
    if (!from_) from_ = now_ms ? now_ms : 1;
    else if ((uint32_t)(now_ms - from_) > longest_) longest_ = now_ms - from_;
  }
  uint32_t longest_ms() const { return longest_; }
  // True when some wait came within `slack_ms` of the timeout, which is as close as the last look
  // before the library gave up can get.
  bool timed_out(uint32_t timeout_ms, uint32_t slack_ms = 100) const { return longest_ + slack_ms >= timeout_ms; }

 private:
  uint32_t from_ = 0, longest_ = 0;
};
#endif
