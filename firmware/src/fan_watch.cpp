// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "fan_watch.h"
#include "fan_policy.h"      // FAN_MIN_RUN_PCT

bool FanWatch::step(uint32_t now_ms, int out_pct, uint32_t pulses, bool enabled) {
  if (!enabled) {
    seen_ = driving_ = stalled_ = false;
    return false;
  }
  if (!seen_) { seen_ = true; last_pulses_ = pulses; win_pulses_ = 0; win_start_ms_ = now_ms; }
  win_pulses_ += (uint32_t)(pulses - last_pulses_);
  last_pulses_ = pulses;
  bool turning = win_pulses_ >= STALL_MIN_PULSES;
  if (turning || (uint32_t)(now_ms - win_start_ms_) >= STALL_WINDOW_MS) { win_pulses_ = 0; win_start_ms_ = now_ms; }
  if (turning) {
    last_turn_ms_ = now_ms;
    stalled_ = false;
  }
  if (out_pct >= FAN_MIN_RUN_PCT) {
    if (!driving_) {
      driving_ = true;
      drive_since_ms_ = now_ms;
      if (!turning) last_turn_ms_ = now_ms;     // the silence is counted from the start of the drive
    }
    if ((uint32_t)(now_ms - drive_since_ms_) >= STALL_SPINUP_MS && (uint32_t)(now_ms - last_turn_ms_) > STALL_SILENT_MS)
      stalled_ = true;
  } else {
    driving_ = false;
  }
  return stalled_;
}
