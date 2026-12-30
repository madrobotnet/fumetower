// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The clock's arithmetic: which places can be chosen and what time it is there. Plain C with no hardware in it, so the
// same file is compiled into the firmware, the PC preview (sim/) and the PC tests (test/).
//
// The time itself comes from the internet as world time (clock.cpp). A place's own time is worked out here and not by
// the C library, because that library keeps one time zone for the whole program and the time zone page shows many.
#ifndef CLOCK_CORE_H
#define CLOCK_CORE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const char *id;        // the name in the time zone database, "Asia/Seoul"; this is what the settings keep
  const char *ko, *en;   // the names on the screen
  const char *posix;     // the rule: "KST-9", "EST5EDT,M3.2.0,M11.1.0"
} tz_city_t;
extern const tz_city_t TZ_CITIES[];
extern const int TZ_CITY_N;

int tz_find(const char *id);                             // the index in TZ_CITIES, or -1
int tz_offset_min(const char *posix, int64_t utc_s);     // minutes east of world time at that moment, summer time included
int tz_minute_of_day(const char *posix, int64_t utc_s);  // 0 to 1439
bool clock_is_night(int minute_of_day);                  // from 11 in the evening to 7 in the morning; false for -1 (not known)

#ifdef __cplusplus
}
#endif
#endif
