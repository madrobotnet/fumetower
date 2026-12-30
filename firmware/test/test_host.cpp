// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC tests for the two modules that have no hardware in them: the report reader and the fan rules.
// Build and run from the firmware folder:  sh test/run.sh
#include <cstdio>
#include <cstring>
#include "../src/printer_state.h"
#include "../src/fan_policy.h"

static int failed = 0, checked = 0;
#define CHECK(cond) do { checked++; if (!(cond)) { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool feed(PrinterState &s, const char *json) {
  static JsonDocument filter = printer_state_filter();
  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, json, DeserializationOption::Filter(filter));
  if (e) { printf("JSON error: %s\n", e.c_str()); failed++; return false; }
  return printer_state_merge(doc, s);
}

static void test_reports() {
  PrinterState s;
  printer_state_reset(s);
  CHECK(!s.seen && s.exhaust_pct == -1 && !strcmp(s.exhaust_src, "none"));

  // A full report in the newer layout: fans are parts of the air duct, the exhaust fan is the
  // part whose id carries kind 3 in bits 4-11; the percent is the low byte of its state.
  CHECK(feed(s, R"({"print":{"gcode_state":"RUNNING","mc_percent":42,"mc_remaining_time":37,"nozzle_temper":255.5,
    "ams":{"ams":[{"id":"0","tray":[{"id":"0"},{"id":"1"}]}]},
    "device":{"type":1,"airduct":{"modeCur":0,"parts":[
      {"id":16,"func":0,"state":70,"range":6553600},
      {"id":32,"func":1,"state":0,"range":6553600},
      {"id":48,"func":2,"state":296,"range":6553600}]}}}})"));
  CHECK(s.seen && s.active && !strcmp(s.gcode_state, "RUNNING"));
  CHECK(s.progress_pct == 42 && s.remaining_min == 37);
  CHECK(s.exhaust_pct == 40);                        // 296 = 0x128, low byte 0x28 = 40
  CHECK(!strcmp(s.exhaust_src, "airduct"));

  // A later report carries only what changed: everything else stays.
  CHECK(feed(s, R"({"print":{"mc_percent":43}})"));
  CHECK(s.progress_pct == 43 && s.active && s.exhaust_pct == 40);

  // Once the air duct list has given the value, the older field is ignored.
  CHECK(feed(s, R"({"print":{"big_fan2_speed":"15","mc_percent":44}})"));
  CHECK(s.exhaust_pct == 40 && !strcmp(s.exhaust_src, "airduct"));

  // The exhaust fan stops; the print finishes.
  CHECK(feed(s, R"({"print":{"device":{"airduct":{"parts":[{"id":48,"state":0}]}}}})"));
  CHECK(s.exhaust_pct == 0);
  CHECK(feed(s, R"({"print":{"gcode_state":"FINISH"}})"));
  CHECK(!s.active);

  // Messages without a "print" object are not ours.
  CHECK(!feed(s, R"({"info":{"command":"get_version","module":[]}})"));
  CHECK(!feed(s, R"({"print":{"nozzle_temper":210}})"));

  // The older layout: big_fan2_speed, 0-15, sent as text.
  PrinterState o;
  printer_state_reset(o);
  CHECK(feed(o, R"({"print":{"gcode_state":"PREPARE","big_fan2_speed":"9","mc_percent":"0"}})"));
  CHECK(o.active && o.exhaust_pct == 60 && !strcmp(o.exhaust_src, "big_fan2_speed"));
  CHECK(feed(o, R"({"print":{"big_fan2_speed":"15"}})"));
  CHECK(o.exhaust_pct == 100);
  CHECK(feed(o, R"({"print":{"big_fan2_speed":0,"gcode_state":"PAUSE"}})"));
  CHECK(o.exhaust_pct == 0 && o.active);
  CHECK(feed(o, R"({"print":{"gcode_state":"IDLE"}})"));
  CHECK(!o.active);

  // Odd values do not escape the 0-100 range.
  PrinterState w;
  printer_state_reset(w);
  CHECK(feed(w, R"({"print":{"mc_percent":250,"big_fan2_speed":"99","mc_remaining_time":-5}})"));
  CHECK(w.progress_pct == 100 && w.exhaust_pct == 100 && w.remaining_min == 0);
  // An air duct list with no exhaust part leaves the value unknown.
  PrinterState n;
  printer_state_reset(n);
  feed(n, R"({"print":{"gcode_state":"RUNNING","device":{"airduct":{"parts":[{"id":16,"state":80},{"id":32,"state":10}]}}}})");
  CHECK(n.active && n.exhaust_pct == -1 && !strcmp(n.exhaust_src, "none"));
}

static FanPolicyInput base_input() {
  FanPolicyInput in;
  in.now_ms = 0; in.manual = false; in.manual_pct = 70;
  in.printer_set = true; in.link_up = true; in.printing = false; in.exhaust_pct = -1;
  in.base_pct = 30; in.quiet_max_pct = 50; in.purge_min = 10;
  return in;
}

static void test_policy() {
  const uint32_t MIN = 60000;
  FanReason why;
  {
    FanPolicy p; FanPolicyInput in = base_input();
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
    in.printing = true; in.now_ms = 1000;                          // a print starts, exhaust not reported
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PRINTING);
    in.exhaust_pct = 0;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PRINTING);
    in.exhaust_pct = 50;                                           // halfway between base and ceiling
    CHECK(p.step(in, &why) == 40 && why == FAN_REASON_TRACKING);
    in.exhaust_pct = 100;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_TRACKING);
    in.printing = false; in.exhaust_pct = 0; in.now_ms = 2000;     // the print ends: purge at base speed
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms = 2000 + 10 * MIN - 1;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms = 2000 + 10 * MIN;
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
  }
  {                                                                // the link drops in the middle of a print
    FanPolicy p; FanPolicyInput in = base_input();
    in.printing = true; in.exhaust_pct = 100;
    CHECK(p.step(in, &why) == 50);
    in.link_up = false; in.printing = false; in.now_ms = 5000;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    in.now_ms = 5000 + 9 * MIN;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    in.link_up = true; in.printing = true; in.exhaust_pct = 0;     // back, still printing
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PRINTING);
    in.link_up = false; in.now_ms += 1000;                         // drops again and stays away
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_HOLD);
    in.now_ms += 10 * MIN;                                         // nothing was said about the time left: ten minutes, then the purge
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms += 10 * MIN - 1;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms += 1;
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
    in.link_up = true; in.printing = false; in.now_ms += 1000;     // back with the print over: nothing to purge any more
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
  }
  {                                                                // the link drops with 3 hours of the print to go and stays away
    FanPolicy p; FanPolicyInput in = base_input();
    in.printing = true; in.exhaust_pct = 100; in.remaining_min = 200;
    CHECK(p.step(in, &why) == 50);
    in.remaining_min = 180; in.now_ms = 20 * MIN;
    CHECK(p.step(in, &why) == 50);
    in.link_up = false; in.printing = false; in.now_ms = 21 * MIN; // what the link still holds of the old report must not matter
    in.remaining_min = 5;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    CHECK(p.hold_left_min(in.now_ms) == 180);
    in.now_ms = 21 * MIN + 11 * MIN;                               // past the ten minutes of before
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    CHECK(p.hold_left_min(in.now_ms) == 169);
    in.now_ms = 21 * MIN + 180 * MIN - 1;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    CHECK(p.hold_left_min(in.now_ms) == 1);
    in.now_ms = 21 * MIN + 180 * MIN;                              // the print should be over: purge, then stop
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    CHECK(p.hold_left_min(in.now_ms) == 0 && p.purge_left_min(in.now_ms, 10) == 10);
    in.now_ms += 10 * MIN;
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
  }
  {                                                                // seen again during the long hold
    FanPolicy p; FanPolicyInput in = base_input();
    in.printing = true; in.remaining_min = 120;
    p.step(in, &why);
    in.link_up = false; in.now_ms = 1 * MIN;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_HOLD);
    in.link_up = true; in.printing = true; in.remaining_min = 90; in.now_ms = 31 * MIN;   // still printing: as if nothing had been
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PRINTING);
    in.link_up = false; in.now_ms = 32 * MIN;                      // away again: the newer figure counts
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_HOLD && p.hold_left_min(in.now_ms) == 90);
    in.link_up = true; in.printing = false; in.now_ms = 50 * MIN;  // back, and the print was stopped meanwhile: purge from now
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms = 60 * MIN;
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
  }
  {                                                                // less than ten minutes to go, a nonsense figure, and the wrap of millis()
    FanPolicy p; FanPolicyInput in = base_input();
    in.printing = true; in.remaining_min = 3; p.step(in, &why);
    in.link_up = false; in.now_ms = 1000; p.step(in, &why);
    CHECK(p.hold_left_min(in.now_ms) == FAN_HOLD_MIN);
    FanPolicy q; in = base_input(); in.printing = true; in.remaining_min = 2000000000; q.step(in, &why);
    in.link_up = false; in.now_ms = 1000; q.step(in, &why);
    CHECK(q.hold_left_min(in.now_ms) == FAN_HOLD_MAX_MIN);
    FanPolicy r; in = base_input(); in.now_ms = 0xFFFFFFFFu - 5 * MIN; in.printing = true; in.remaining_min = 60; r.step(in, &why);
    in.link_up = false; in.now_ms += MIN; CHECK(r.step(in, &why) == 30 && why == FAN_REASON_HOLD);
    in.now_ms += 59 * MIN; CHECK(r.step(in, &why) == 30 && why == FAN_REASON_HOLD);       // millis() has wrapped by now
    in.now_ms += MIN; CHECK(r.step(in, &why) == 30 && why == FAN_REASON_PURGE);
  }
  {                                                                // back while holding, print already over: purge
    FanPolicy p; FanPolicyInput in = base_input();
    in.printing = true;
    p.step(in, &why);
    in.link_up = false; in.now_ms = 1000;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_HOLD);
    in.link_up = true; in.printing = false; in.now_ms = 3 * MIN;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
  }
  {                                                                // manual wins, and automatic picks up where the printer is
    FanPolicy p; FanPolicyInput in = base_input();
    in.manual = true;
    CHECK(p.step(in, &why) == 70 && why == FAN_REASON_MANUAL);
    in.manual_pct = 0;
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_MANUAL);
    in.manual_pct = 3;                                             // below what a fan can hold: raised to the minimum
    CHECK(p.step(in, &why) == FAN_MIN_RUN_PCT);
    in.printing = true; in.exhaust_pct = 100; in.manual_pct = 20;
    CHECK(p.step(in, &why) == 20 && why == FAN_REASON_MANUAL);
    in.manual = false;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_TRACKING);
  }
  {                                                                // busy: no restart for an update, whatever sets the speed
    FanPolicy p; FanPolicyInput in = base_input();
    p.step(in, &why); CHECK(!p.busy());
    in.exhaust_pct = 100; p.step(in, &why);                        // the exhaust fan switched on by hand is no print
    CHECK(why == FAN_REASON_TRACKING && !p.busy());
    in.printing = true; p.step(in, &why); CHECK(p.busy());
    in.printing = false; in.now_ms = MIN; p.step(in, &why);        // purge, while the tower follows the exhaust fan
    CHECK(why == FAN_REASON_TRACKING && p.busy());
    in.manual = true; in.now_ms = 10 * MIN; p.step(in, &why);      // purge in manual mode
    CHECK(why == FAN_REASON_MANUAL && p.busy());
    in.now_ms = 11 * MIN; p.step(in, &why); CHECK(!p.busy());
    in.printing = true; in.remaining_min = 30; p.step(in, &why);
    in.link_up = false; in.now_ms = 12 * MIN; p.step(in, &why);    // hold in manual mode
    in.now_ms = 41 * MIN; p.step(in, &why);
    CHECK(why == FAN_REASON_MANUAL && p.busy());
    in.now_ms = 42 * MIN; p.step(in, &why); CHECK(p.busy());       // its purge
    in.now_ms = 52 * MIN; p.step(in, &why); CHECK(!p.busy());
  }
  {                                                                // no printer saved, odd settings
    FanPolicy p; FanPolicyInput in = base_input();
    in.printer_set = false; in.printing = true;
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_NO_PRINTER);
    in.printer_set = true; in.base_pct = 60; in.quiet_max_pct = 40; in.exhaust_pct = 100;   // ceiling under the base
    CHECK(p.step(in, &why) == 60);
    in.base_pct = 0; in.quiet_max_pct = 50; in.exhaust_pct = 0;                             // base 0: off until the exhaust fan runs
    CHECK(p.step(in, &why) == 0);
    in.exhaust_pct = 10;                                                                    // 5 % would stall: minimum
    CHECK(p.step(in, &why) == FAN_MIN_RUN_PCT);
    in.purge_min = 0; in.printing = false; in.exhaust_pct = 0;                              // no purge asked for, exhaust fan off
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
  }
  {                                                                // the minutes the resting screen counts down after a print
    FanPolicy p; FanReason why; FanPolicyInput in = {};
    in.printer_set = in.link_up = in.printing = true; in.exhaust_pct = 0; in.base_pct = 30; in.quiet_max_pct = 50; in.purge_min = 10;
    in.now_ms = 0xFFFFFFFFu - 60000u;                              // close to the end of millis()
    p.step(in, &why);
    CHECK(p.purge_left_min(in.now_ms, 10) == 0);                   // none while it prints
    in.printing = false; p.step(in, &why);
    CHECK(p.purge_left_min(in.now_ms, 10) == 10);
    CHECK(p.purge_left_min(in.now_ms + 60001u, 10) == 9);
    CHECK(p.purge_left_min(in.now_ms + 9u * 60000u + 1u, 10) == 1);
    CHECK(p.purge_left_min(in.now_ms + 10u * 60000u, 10) == 0);
    CHECK(p.purge_left_min(in.now_ms, 0) == 0);
    in.now_ms += 10u * 60000u; p.step(in, &why);
    CHECK(p.purge_left_min(in.now_ms, 10) == 0);
  }
  {                                                                // purge off must not shorten the hold after a lost link
    FanPolicy p; FanPolicyInput in = base_input();
    in.purge_min = 0; in.printing = true; in.exhaust_pct = 100;
    CHECK(p.step(in, &why) == 50);
    in.link_up = false; in.printing = false; in.now_ms = 2000;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    in.now_ms = 2000 + (FAN_HOLD_MIN * MIN) - 1;
    CHECK(p.step(in, &why) == 50 && why == FAN_REASON_HOLD);
    in.now_ms = 2000 + (FAN_HOLD_MIN * MIN);
    CHECK(p.step(in, &why) == 0 && why == FAN_REASON_IDLE);
  }
  {                                                                // base 0: the purge still turns the fan
    FanPolicy p; FanPolicyInput in = base_input();
    in.base_pct = 0; in.printing = true; in.exhaust_pct = 80;
    CHECK(p.step(in, &why) == 40 && why == FAN_REASON_TRACKING);
    in.printing = false; in.exhaust_pct = 0; in.now_ms = 1000;
    CHECK(p.step(in, &why) == FAN_MIN_RUN_PCT && why == FAN_REASON_PURGE);
  }
  {                                                                // exhaust fan switched on by hand, no print
    FanPolicy p; FanPolicyInput in = base_input(); FanReason r;
    in.exhaust_pct = 0;
    CHECK(p.step(in, &r) == 0 && r == FAN_REASON_IDLE);
    in.exhaust_pct = 100; in.now_ms = 1000;
    CHECK(p.step(in, &r) == 50 && r == FAN_REASON_TRACKING);
    in.exhaust_pct = 50;
    CHECK(p.step(in, &r) == 40 && r == FAN_REASON_TRACKING);
    in.exhaust_pct = 0;                                            // switched off again: no purge follows
    CHECK(p.step(in, &r) == 0 && r == FAN_REASON_IDLE);
    in.exhaust_pct = 100; in.link_up = false;                      // a value from before a lost link is not believed
    CHECK(p.step(in, &r) == 0 && r == FAN_REASON_IDLE);
    in.link_up = true; in.printer_set = false;
    CHECK(p.step(in, &r) == 0 && r == FAN_REASON_NO_PRINTER);
    in.printer_set = true; in.base_pct = 0; in.quiet_max_pct = 50; in.exhaust_pct = 10;   // 5 % would stall
    CHECK(p.step(in, &r) == FAN_MIN_RUN_PCT && r == FAN_REASON_TRACKING);
    in.manual = true; in.manual_pct = 0; in.exhaust_pct = 100;     // manual still wins
    CHECK(p.step(in, &r) == 0 && r == FAN_REASON_MANUAL);
  }
  {                                                                // exhaust fan during the purge: the higher speed wins
    FanPolicy p; FanPolicyInput in = base_input(); FanReason r;
    in.printing = true; in.exhaust_pct = 0; in.now_ms = 1000; p.step(in, &r);
    in.printing = false; in.now_ms = 2000;
    CHECK(p.step(in, &r) == 30 && r == FAN_REASON_PURGE);
    in.exhaust_pct = 100;
    CHECK(p.step(in, &r) == 50 && r == FAN_REASON_TRACKING);
    in.exhaust_pct = 0;
    CHECK(p.step(in, &r) == 30 && r == FAN_REASON_PURGE);
    in.now_ms = 2000 + 10 * 60000;                                 // purge over, exhaust still off
    CHECK(p.step(in, &r) == 0 && r == FAN_REASON_IDLE);
  }
  {                                                                // millis() wrapping round during a purge
    FanPolicy p; FanPolicyInput in = base_input();
    in.now_ms = 0xFFFFFFFFu - 2 * MIN; in.printing = true;
    p.step(in, &why);
    in.printing = false; in.now_ms += 1000;
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms += 5 * MIN;                                          // has wrapped past zero
    CHECK(p.step(in, &why) == 30 && why == FAN_REASON_PURGE);
    in.now_ms += 5 * MIN;
    CHECK(p.step(in, &why) == 0);
  }
}

int main() {
  test_reports();
  test_policy();
  printf("%d checks, %d failed\n", checked, failed);
  return failed ? 1 : 0;
}
