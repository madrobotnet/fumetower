// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// What speed the tower's fan should run at. Plain C++ with no hardware in it, so the same file is
// compiled into the firmware and into the PC tests (test/).
//
// The rules:
//   manual           the speed chosen on the screen or the web page, nothing else matters
//   printing         at least base_pct; when the printer reports its own exhaust fan, the speed
//                    rises with it, from base_pct (printer fan at 0 %) to quiet_max_pct (at 100 %)
//   print just ended run at base_pct (at least FAN_MIN_RUN_PCT) for purge_min minutes, to clear
//                    what is still in the chamber and the hose; purge_min 0 switches this off
//   link lost        if the connection drops while a print was running, the print is taken to go on
//                    unseen: hold the last speed for as long as the printer last said the print would
//                    still take, and for FAN_HOLD_MIN minutes at least (also when it never said), then
//                    purge as after any print and stop. The minimum is fixed, so that turning the purge
//                    off does not also stop the fan at every short loss of connection. If the printer is
//                    seen again in between, what it reports counts from then on
//   no print         the printer's exhaust fan can also be switched on by hand. While it runs, the
//                    tower follows it the same way, so that it does not stand in the hose as a plug
//                    of carbon; during the purge the higher of the two speeds wins
//   otherwise        off
// A speed that is not zero is never below FAN_MIN_RUN_PCT: PC fans stall or switch off under a few
// percent of PWM (the ARCTIC P12 Pro stops below 5 %).
#ifndef FAN_POLICY_H
#define FAN_POLICY_H

#include <stdint.h>

#define FAN_MIN_RUN_PCT 10
#define FAN_HOLD_MIN    10
#define FAN_HOLD_MAX_MIN 10080   // a week: no remaining time above this is believed

enum FanReason {
  FAN_REASON_IDLE,        // nothing to do
  FAN_REASON_MANUAL,
  FAN_REASON_PRINTING,    // base speed, the printer's exhaust fan is off or not reported
  FAN_REASON_TRACKING,    // following the printer's exhaust fan, with or without a print
  FAN_REASON_PURGE,       // after a print
  FAN_REASON_HOLD,        // connection lost during a print
  FAN_REASON_NO_PRINTER   // no printer saved
};

struct FanPolicyInput {
  uint32_t now_ms;
  bool manual;
  int manual_pct;         // 0-100
  bool printer_set;       // a printer is saved in the settings
  bool link_up;           // connected and reporting
  bool printing;          // valid only while link_up
  int exhaust_pct;        // the printer's exhaust fan, 0-100; -1 when it is not reported
  int remaining_min = -1; // what the printer last said the print still takes; -1 when it is not reported
  int base_pct;           // 0-100
  int quiet_max_pct;      // 0-100, the ceiling in automatic mode
  int purge_min;          // minutes
};

class FanPolicy {
 public:
  // Returns the target speed, 0-100, and writes why into *reason (may be null).
  int step(const FanPolicyInput &in, FanReason *reason);
  // Minutes the purge after a print still has to go, rounded up; 0 when there is none.
  int purge_left_min(uint32_t now_ms, int purge_min) const;
  // Minutes the hold after a lost connection still has to go, rounded up; 0 when there is none.
  int hold_left_min(uint32_t now_ms) const;
  // A print, the hold after a lost connection or the purge is going on, whatever sets the speed: following the
  // printer's exhaust fan and manual mode hide the phase in the reason that step() gives.
  bool busy() const { return phase_ != PHASE_IDLE; }

 private:
  enum Phase { PHASE_IDLE, PHASE_PRINT, PHASE_PURGE, PHASE_HOLD };
  Phase phase_ = PHASE_IDLE;
  uint32_t phase_start_ms_ = 0;
  int last_auto_pct_ = 0;
  int seen_remaining_min_ = -1;      // from the last step in which the print was seen
  uint32_t hold_ms_ = 0;             // how long the hold that began at phase_start_ms_ lasts
};

const char *fan_reason_name(FanReason r);

#endif
