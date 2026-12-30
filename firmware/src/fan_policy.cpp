// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "fan_policy.h"

static int clamp_pct(int v) { return v < 0 ? 0 : v > 100 ? 100 : v; }

// Never between 1 % and FAN_MIN_RUN_PCT: the fan either stands still or turns reliably.
static int runnable(int pct) {
  pct = clamp_pct(pct);
  return pct == 0 ? 0 : pct < FAN_MIN_RUN_PCT ? FAN_MIN_RUN_PCT : pct;
}

int FanPolicy::step(const FanPolicyInput &in, FanReason *reason) {
  FanReason why = FAN_REASON_IDLE;
  int target = 0;
  int base = clamp_pct(in.base_pct);
  int top = clamp_pct(in.quiet_max_pct);
  if (top < base) top = base;
  // Unsigned subtraction stays right when millis() wraps round after 49 days.
  uint32_t purge_ms = (uint32_t)(in.purge_min < 0 ? 0 : in.purge_min) * 60000u;
  uint32_t elapsed = (uint32_t)(in.now_ms - phase_start_ms_);

  // The phase follows the printer even in manual mode, so that switching back to automatic in the
  // middle of a print or a purge picks up where the printer is.
  if (!in.printer_set) {
    phase_ = PHASE_IDLE;
  } else if (in.link_up) {
    if (in.printing) {
      phase_ = PHASE_PRINT;
      seen_remaining_min_ = in.remaining_min;
    } else if (phase_ == PHASE_PRINT || phase_ == PHASE_HOLD) {
      phase_ = PHASE_PURGE;                       // the print ended (or ended while we could not see it)
      phase_start_ms_ = in.now_ms;
      elapsed = 0;
    }
  } else if (phase_ == PHASE_PRINT) {
    phase_ = PHASE_HOLD;                          // lost sight of a running print
    phase_start_ms_ = in.now_ms;
    elapsed = 0;
    int left = seen_remaining_min_ > FAN_HOLD_MAX_MIN ? FAN_HOLD_MAX_MIN : seen_remaining_min_;
    hold_ms_ = (uint32_t)(left > FAN_HOLD_MIN ? left : FAN_HOLD_MIN) * 60000u;
  }
  if (phase_ == PHASE_HOLD && elapsed >= hold_ms_) {
    phase_ = PHASE_PURGE;                         // by the printer's own word the print is over now
    phase_start_ms_ = in.now_ms;
    elapsed = 0;
  }
  if (phase_ == PHASE_PURGE && elapsed >= purge_ms) phase_ = PHASE_IDLE;

  // The printer's exhaust fan is believed only while the link is up: a value from before a lost
  // connection says nothing about now.
  bool exhaust_on = in.printer_set && in.link_up && in.exhaust_pct > 0;
  int follow = exhaust_on ? base + (top - base) * clamp_pct(in.exhaust_pct) / 100 : 0;
  if (exhaust_on && follow < FAN_MIN_RUN_PCT) follow = FAN_MIN_RUN_PCT;   // base 0 must not leave the tower standing in the way

  switch (phase_) {
    case PHASE_PRINT:
      if (exhaust_on) {
        target = follow;
        why = FAN_REASON_TRACKING;
      } else {
        target = base;
        why = FAN_REASON_PRINTING;
      }
      last_auto_pct_ = target;
      break;
    case PHASE_PURGE:
      target = base < FAN_MIN_RUN_PCT ? FAN_MIN_RUN_PCT : base;      // a purge that stands still would be no purge
      why = FAN_REASON_PURGE;
      if (follow > target) { target = follow; why = FAN_REASON_TRACKING; }
      break;
    case PHASE_HOLD:
      target = last_auto_pct_;
      why = FAN_REASON_HOLD;
      break;
    case PHASE_IDLE:
      why = in.printer_set ? FAN_REASON_IDLE : FAN_REASON_NO_PRINTER;
      // The exhaust fan switched on by hand with no print running: a tower that stood still would
      // only be a plug of carbon in the hose.
      if (exhaust_on) { target = follow; why = FAN_REASON_TRACKING; }
      break;
  }

  if (in.manual) {
    target = in.manual_pct;
    why = FAN_REASON_MANUAL;
  }
  if (reason) *reason = why;
  return runnable(target);
}

int FanPolicy::purge_left_min(uint32_t now_ms, int purge_min) const {
  uint32_t all = (uint32_t)(purge_min < 0 ? 0 : purge_min) * 60000u, gone = (uint32_t)(now_ms - phase_start_ms_);
  return phase_ != PHASE_PURGE || gone >= all ? 0 : (int)((all - gone + 59999u) / 60000u);
}

int FanPolicy::hold_left_min(uint32_t now_ms) const {
  uint32_t gone = (uint32_t)(now_ms - phase_start_ms_);
  return phase_ != PHASE_HOLD || gone >= hold_ms_ ? 0 : (int)((hold_ms_ - gone + 59999u) / 60000u);
}

const char *fan_reason_name(FanReason r) {
  switch (r) {
    case FAN_REASON_MANUAL:     return "manual";
    case FAN_REASON_PRINTING:   return "printing";
    case FAN_REASON_TRACKING:   return "tracking";
    case FAN_REASON_PURGE:      return "purge";
    case FAN_REASON_HOLD:       return "hold";
    case FAN_REASON_NO_PRINTER: return "no_printer";
    default:                    return "idle";
  }
}
