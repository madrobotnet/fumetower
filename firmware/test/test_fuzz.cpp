// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Throws damaged and hostile printer reports at the report reader (src/printer_state.*), built
// with the address and undefined-behaviour sanitizers. Nothing is checked but this: it must not
// crash, read out of bounds, or leave values outside their ranges. The sequence is fixed, so a
// failure can be repeated.
#include <ArduinoJson.h>
#include <cstdio>
#include <cstring>
#include <string>
#include "../src/printer_state.h"

static uint32_t seed = 20261130;
static uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

static const char *SAMPLES[] = {
  "{\"print\":{\"gcode_state\":\"RUNNING\",\"mc_percent\":42,\"mc_remaining_time\":63,\"big_fan2_speed\":\"9\","
  "\"device\":{\"airduct\":{\"modeCur\":0,\"parts\":[{\"id\":16,\"func\":0,\"state\":100,\"range\":6553600},"
  "{\"id\":32,\"func\":1,\"state\":0,\"range\":6553600},{\"id\":48,\"func\":2,\"state\":296,\"range\":6553600}]}}}}",
  "{\"print\":{\"gcode_state\":\"FINISH\",\"mc_percent\":100,\"mc_remaining_time\":0}}",
  "{\"print\":{\"gcode_state\":\"PAUSE\",\"big_fan2_speed\":\"15\"}}",
  "{\"print\":{\"device\":{\"airduct\":{\"parts\":[{\"id\":48,\"state\":65535}]}}}}",
  "{\"info\":{\"command\":\"get_version\",\"module\":[{\"name\":\"ota\",\"sw_ver\":\"01.00.00.00\"}]}}",
};
static const char *SPLICE[] = {"null", "true", "-1", "4294967296", "1e999", "\"\"", "\"RUNNING\"", "[]", "{}", "[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]",
                               "{\"id\":48,\"state\":-5}", "\"\\u0000\"", "9999999999999999999999", "{\"parts\":{\"id\":48}}", "\"48\"", "0.5", "-2147483649"};

int main() {
  JsonDocument filter = printer_state_filter();
  PrinterState st;
  printer_state_reset(st);
  int parsed = 0, runs = 0;
  for (int i = 0; i < 300000; i++) {
    std::string s = SAMPLES[rnd() % (sizeof SAMPLES / sizeof *SAMPLES)];
    int edits = 1 + rnd() % 4;
    for (int e = 0; e < edits && !s.empty(); e++) {
      size_t at = rnd() % s.size();
      switch (rnd() % 6) {
        case 0: s[at] = (char)(rnd() & 0xFF); break;                                  // any byte
        case 1: s.erase(at, 1 + rnd() % 8); break;                                    // a piece missing
        case 2: s.resize(at); break;                                                  // cut short
        case 3: s.insert(at, SPLICE[rnd() % (sizeof SPLICE / sizeof *SPLICE)]); break; // something else in its place
        case 4: {                                                                     // a value replaced by another kind
          size_t colon = s.find(':', at);
          if (colon != std::string::npos) {
            size_t end = s.find_first_of(",}]", colon);
            if (end != std::string::npos) s.replace(colon + 1, end - colon - 1, SPLICE[rnd() % (sizeof SPLICE / sizeof *SPLICE)]);
          }
          break;
        }
        case 5: s.insert(at, s.substr(rnd() % s.size(), rnd() % 40)); break;          // a piece repeated
      }
    }
    if (rnd() % 16 == 0) printer_state_reset(st);
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, s.data(), s.size(), DeserializationOption::Filter(filter),
                                               DeserializationOption::NestingLimit(24));
    runs++;
    if (err) continue;
    parsed++;
    printer_state_merge(doc, st);
    bool sane = st.exhaust_pct >= -1 && st.exhaust_pct <= 100 && st.progress_pct >= -1 && st.progress_pct <= 100 &&
                memchr(st.gcode_state, 0, sizeof st.gcode_state) != nullptr && st.exhaust_src != nullptr;
    if (!sane) {
      printf("FAIL after %d runs: exhaust %d progress %d\n  input: %s\n", runs, st.exhaust_pct, st.progress_pct, s.c_str());
      return 1;
    }
  }
  printf("%d damaged reports, %d of them still valid JSON, 0 failed\n", runs, parsed);
  return 0;
}
