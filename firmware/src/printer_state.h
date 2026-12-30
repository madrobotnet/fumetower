// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Reads a Bambu Lab printer's status report (the JSON it publishes on its own MQTT broker) and
// keeps the few values the tower needs. Plain C++ plus ArduinoJson, so it also compiles for the
// PC tests (test/).
//
// The printer sends everything once after a "pushall" request and afterwards only what changed,
// so merge() updates just the fields a report carries and leaves the rest as they were.
//
// Where the exhaust fan's speed comes from (first match wins and is remembered in exhaust_src):
//   "airduct"         print.device.airduct.parts[]: the part whose id has kind 3 in bits 4-11
//                     (1 part cooling, 2 auxiliary, 3 exhaust); its state's low byte is the percent.
//                     This is how the open-source Bambu Bar app (MIT) reads the H2 family.
//   "big_fan2_speed"  print.big_fan2_speed, 0-15, the older field for the chamber fan.
// No report from an X2D has been seen by the author; exhaust_src on the web page shows which field
// a given printer actually sends.
#ifndef PRINTER_STATE_H
#define PRINTER_STATE_H

#include <ArduinoJson.h>

struct PrinterState {
  bool seen;               // at least one report was read
  char gcode_state[16];    // IDLE, PREPARE, RUNNING, PAUSE, FINISH, FAILED, ...
  bool active;             // a print is under way: PREPARE, RUNNING or PAUSE
  int exhaust_pct;         // 0-100, or -1 while no report has carried it
  const char *exhaust_src; // "airduct", "big_fan2_speed" or "none"
  int progress_pct;        // 0-100, or -1
  int remaining_min;       // or -1
};

void printer_state_reset(PrinterState &s);

// The fields worth keeping out of a report that can run to tens of kilobytes.
JsonDocument printer_state_filter();

// Applies one report. Returns true when it carried anything this module reads.
bool printer_state_merge(JsonVariantConst report, PrinterState &s);

#endif
