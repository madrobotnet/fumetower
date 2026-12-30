// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "alive.h"
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <esp_timer.h>

static AliveWatch watch;
RTC_NOINIT_ATTR static AliveNote note;      // survives a restart, not a power cut
static int restarted_for = -1;
static bool gave_up = false;

static const char *NAMES[ALIVE_PARTS] = {"the main loop", "the screen", "the printer connection"};

// Runs on the timer's own task, which none of the watched parts can hold up.
static void look(void *) {
  uint32_t now = millis();
  if (note.restarts && now > ALIVE_GOOD_AFTER_MS) alive_set(note, ALIVE_PARTS, 0);
  int p = watch.stuck(now);
  if (p < 0 || gave_up) return;
  if (note.restarts >= ALIVE_MAX_RESTARTS) {
    gave_up = true;
    Serial.printf("[Alive] Restarting did not help: %s stands still again. Left running as it is.\n", NAMES[p]);
    return;
  }
  Serial.printf("[Alive] %s has stood still for too long, restarting\n", NAMES[p]);
  alive_set(note, p, note.restarts + 1);
  esp_restart();
}

void alive_begin() {
  if (!alive_valid(note)) alive_set(note, ALIVE_PARTS, 0);
  if (esp_reset_reason() == ESP_RST_SW && note.part < ALIVE_PARTS) restarted_for = note.part;
  alive_set(note, ALIVE_PARTS, note.restarts);        // told once
  esp_timer_create_args_t a = {};
  a.callback = look;
  a.name = "alive";
  esp_timer_handle_t t = nullptr;
  if (esp_timer_create(&a, &t) != ESP_OK || esp_timer_start_periodic(t, 5000000) != ESP_OK) Serial.println("[Alive] The watch did not start");
}

void alive_beat(AlivePart part) { watch.beat(part, millis()); }

const char *alive_restart_reason() {
  static char words[56];
  if (restarted_for < 0) return nullptr;
  snprintf(words, sizeof words, "%s had stood still", NAMES[restarted_for]);
  return words;
}
