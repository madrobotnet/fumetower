// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The time of day. The board has no clock that runs without power, so world time is asked from an internet time server
// once Wi-Fi is up, and again about once an hour; which place's time is shown is a setting (clock_core.h has the list).
// This is the only thing the firmware asks from the internet, and it asks only while a place is chosen.
#ifndef CLOCK_H
#define CLOCK_H
#include <stdint.h>

void clock_loop(bool wifi_up);      // call often
int clock_city();                   // the index in TZ_CITIES whose time is shown, or -1 for no clock
uint32_t clock_utc_min();           // world time in minutes since 1970, or 0 while it is not known

#endif
