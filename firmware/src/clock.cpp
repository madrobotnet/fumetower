// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "clock.h"
#include "clock_core.h"
#include "settings.h"
#include <Arduino.h>
#include <time.h>
#if __has_include(<esp_sntp.h>)
#include <esp_sntp.h>
#else
#include <lwip/apps/sntp.h>
#endif

static bool asking = false;
static const time_t PLAUSIBLE = 1790000000;      // September 2026: anything earlier is the counter the chip starts with

int clock_city() {
  if (settings.time_zone[0]) return tz_find(settings.time_zone);      // "-" is no place: -1
  return settings.lang == 0 ? tz_find("Asia/Seoul") : -1;             // never chosen: Korean is as good as a choice, English is not
}

static void stop_asking() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_sntp_stop();
#else
  sntp_stop();
#endif
}

void clock_loop(bool wifi_up) {
  bool want = clock_city() >= 0;
  if (want && !asking && wifi_up) {
    configTime(0, 0, "pool.ntp.org", "time.google.com");              // world time; the place is worked out by clock_core.c
    asking = true;
    Serial.println("[Clock] Asking a time server");
  } else if (!want && asking) {
    stop_asking();
    asking = false;
    Serial.println("[Clock] No place is chosen: not asking any more");
  }
  static bool told = false;
  if (!told && time(nullptr) > PLAUSIBLE) { told = true; Serial.println("[Clock] The time is known"); }
}

uint32_t clock_utc_min() {
  time_t t = time(nullptr);
  return t > PLAUSIBLE ? (uint32_t)(t / 60) : 0;
}
