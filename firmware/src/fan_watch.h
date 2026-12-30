// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Notices a fan that should be turning and is not. Plain C++ with no hardware in it, so the same
// file is compiled into the firmware and into the PC tests (test/).
//
// The rule (the user, 2026-11-30: a fan that does not turn is a fault and must be shown):
//   the fan is being driven at FAN_MIN_RUN_PCT or more, it has had STALL_SPINUP_MS to start, and
//   its tachometer wire has been silent for more than STALL_SILENT_MS  ->  stalled.
// The warning goes away by itself when pulses come back. It stays while the fan is switched off,
// because nothing can be learnt about the fan then; it is gone after a restart or when the watch
// is switched off (web page), which is also what a setup without the tachometer wire needs.
#ifndef FAN_WATCH_H
#define FAN_WATCH_H

#include <stdint.h>

#define STALL_SPINUP_MS  5000
#define STALL_SILENT_MS  3000
#define STALL_MIN_PULSES 2      // pulses within STALL_WINDOW_MS that count as turning: one stray edge is not a fan
#define STALL_WINDOW_MS  1000   // well under STALL_SILENT_MS. Counting over a window, not per call, keeps the watch
                                // independent of how often it is called: fans down to about 40 rpm count as turning

class FanWatch {
 public:
  // now_ms   time of this call
  // out_pct  what is being output to the fan now, 0-100
  // pulses   tachometer pulses counted since power-on (only ever grows; may wrap)
  // enabled  the watch is on and a tachometer pin is configured
  // Returns true while the fan counts as stalled.
  bool step(uint32_t now_ms, int out_pct, uint32_t pulses, bool enabled);
  bool stalled() const { return stalled_; }

 private:
  bool seen_ = false;          // last_pulses_ is valid
  bool driving_ = false;
  bool stalled_ = false;
  uint32_t last_pulses_ = 0;
  uint32_t win_pulses_ = 0;    // pulses in the window that began at win_start_ms_
  uint32_t win_start_ms_ = 0;
  uint32_t drive_since_ms_ = 0;
  uint32_t last_turn_ms_ = 0;
};

#endif
