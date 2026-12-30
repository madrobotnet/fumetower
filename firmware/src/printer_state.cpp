// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "printer_state.h"
#include <stdlib.h>
#include <string.h>

void printer_state_reset(PrinterState &s) {
  s.seen = false;
  s.gcode_state[0] = 0;
  s.active = false;
  s.exhaust_pct = -1;
  s.exhaust_src = "none";
  s.progress_pct = -1;
  s.remaining_min = -1;
}

JsonDocument printer_state_filter() {
  JsonDocument f;
  JsonObject p = f["print"].to<JsonObject>();
  p["gcode_state"] = true;
  p["mc_percent"] = true;
  p["mc_remaining_time"] = true;
  p["big_fan2_speed"] = true;
  p["device"]["airduct"]["parts"][0]["id"] = true;
  p["device"]["airduct"]["parts"][0]["state"] = true;
  return f;
}

// Some models send numbers as text ("15"), others as numbers.
static bool read_int(JsonVariantConst v, int *out) {
  if (v.is<const char *>()) {
    const char *t = v.as<const char *>();
    if (!t || !*t) return false;
    char *end = nullptr;
    long n = strtol(t, &end, 10);
    if (end == t) return false;
    *out = (int)n;
    return true;
  }
  if (v.is<long>() || v.is<double>()) {
    *out = (int)v.as<long>();
    return true;
  }
  return false;
}

static int clamp_pct(int v) { return v < 0 ? 0 : v > 100 ? 100 : v; }

bool printer_state_merge(JsonVariantConst report, PrinterState &s) {
  JsonObjectConst print = report["print"];
  if (print.isNull()) return false;
  bool any = false;

  const char *gs = print["gcode_state"];
  if (gs) {
    strncpy(s.gcode_state, gs, sizeof s.gcode_state - 1);
    s.gcode_state[sizeof s.gcode_state - 1] = 0;
    s.active = !strcmp(gs, "RUNNING") || !strcmp(gs, "PREPARE") || !strcmp(gs, "PAUSE");
    any = true;
  }
  int n;
  if (read_int(print["mc_percent"], &n)) { s.progress_pct = clamp_pct(n); any = true; }
  if (read_int(print["mc_remaining_time"], &n)) { s.remaining_min = n < 0 ? 0 : n; any = true; }

  JsonArrayConst parts = print["device"]["airduct"]["parts"];
  if (!parts.isNull()) {
    for (JsonObjectConst part : parts) {
      int id, state;
      if (!read_int(part["id"], &id) || !read_int(part["state"], &state)) continue;
      if (((id >> 4) & 0xFF) != 3) continue;
      s.exhaust_pct = clamp_pct(state & 0xFF);
      s.exhaust_src = "airduct";
      any = true;
      break;
    }
  }
  // The older field only counts on printers that never sent an exhaust part in the air duct list.
  if (strcmp(s.exhaust_src, "airduct") != 0 && read_int(print["big_fan2_speed"], &n)) {
    if (n < 0) n = 0;
    if (n > 15) n = 15;
    s.exhaust_pct = (n * 100 + 7) / 15;
    s.exhaust_src = "big_fan2_speed";
    any = true;
  }

  if (any) s.seen = true;
  return any;
}
