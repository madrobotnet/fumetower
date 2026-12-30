// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "settings.h"
#include "board.h"
#include "fan.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <nvs_flash.h>

Settings settings;

static Preferences nvs;
static const char *NS = "fumetower";
static uint32_t dirty_since = 0;       // 0: nothing waiting
static const uint32_t SAVE_DELAY_MS = 3000;
static bool erased = false;            // set by settings_erase(): the values still in RAM must not be written back

static uint32_t run_minutes = 0;       // as stored
static uint32_t run_ms_pending = 0;    // not yet counted into run_minutes
static uint32_t run_unsaved_min = 0;
static const uint32_t RUN_SAVE_EVERY_MIN = 10;   // flash wear: at most one write per 10 minutes of running

static void copy(char *dst, size_t n, const String &s) {
  strncpy(dst, s.c_str(), n - 1);
  dst[n - 1] = 0;
}

void settings_load() {
  nvs.begin(NS, true);
  copy(settings.wifi_ssid, sizeof settings.wifi_ssid, nvs.getString("ssid", ""));
  copy(settings.wifi_pass, sizeof settings.wifi_pass, nvs.getString("pass", ""));
  copy(settings.printer_host, sizeof settings.printer_host, nvs.getString("p_host", ""));
  copy(settings.printer_serial, sizeof settings.printer_serial, nvs.getString("p_serial", ""));
  copy(settings.access_code, sizeof settings.access_code, nvs.getString("p_code", ""));
  copy(settings.printer_name, sizeof settings.printer_name, nvs.getString("p_name", ""));
  settings.verify_cert = nvs.getBool("p_verify", true);
  settings.base_pct = nvs.getUChar("f_base", 30);
  settings.quiet_max_pct = nvs.getUChar("f_max", 50);
  settings.purge_min = nvs.getUChar("f_purge", 10);
  settings.manual = nvs.getBool("f_manual", false);
  settings.manual_pct = nvs.getUChar("f_mpct", 50);
  settings.stall_watch = nvs.getBool("f_watch", true);
  settings.pwm_pin = nvs.getChar("f_pwm", FAN_PIN_PWM);
  if (!fan_pwm_pin_ok(settings.pwm_pin)) settings.pwm_pin = FAN_PIN_PWM;
  settings.tach_pin = nvs.getChar("f_tach", FAN_PIN_TACH);
  if (!fan_pins_ok(settings.pwm_pin, settings.tach_pin)) settings.tach_pin = -1;   // a value no build offers, or the PWM pin: shown and saved as "not connected"
  settings.limit_hours = nvs.getUShort("limit_h", 200);
  // Three levels since 0.6.0, under a key of its own: a value saved for the old five levels would mean something else.
  settings.brightness = nvs.getUChar("bright3", 2);
  if (settings.brightness < 1 || settings.brightness > 3) settings.brightness = 2;
  // Until 0.5.1 this was a yes/no ("sleep"), with five minutes built in: a saved yes becomes 5, a saved no 0.
  settings.sleep_min = nvs.getUChar("sleep_min", nvs.getBool("sleep", true) ? 5 : 0);
  settings.rest_mode = nvs.getUChar("rest_mode", 0);
  if (settings.rest_mode > 2) settings.rest_mode = 0;
  copy(settings.time_zone, sizeof settings.time_zone, nvs.getString("tz", ""));
  settings.update_look = nvs.getBool("upd_look", true);
  settings.lang = nvs.getUChar("lang", 1);
  run_minutes = nvs.getULong("run_min", 0);
  nvs.end();
}

void settings_save() {
  if (erased) return;
  nvs.begin(NS, false);
  nvs.putString("ssid", settings.wifi_ssid);
  nvs.putString("pass", settings.wifi_pass);
  nvs.putString("p_host", settings.printer_host);
  nvs.putString("p_serial", settings.printer_serial);
  nvs.putString("p_code", settings.access_code);
  nvs.putString("p_name", settings.printer_name);
  nvs.putBool("p_verify", settings.verify_cert);
  nvs.putUChar("f_base", settings.base_pct);
  nvs.putUChar("f_max", settings.quiet_max_pct);
  nvs.putUChar("f_purge", settings.purge_min);
  nvs.putBool("f_manual", settings.manual);
  nvs.putUChar("f_mpct", settings.manual_pct);
  nvs.putBool("f_watch", settings.stall_watch);
  nvs.putChar("f_pwm", settings.pwm_pin);
  nvs.putChar("f_tach", settings.tach_pin);
  nvs.putUShort("limit_h", settings.limit_hours);
  nvs.putUChar("bright3", settings.brightness);
  nvs.putUChar("sleep_min", settings.sleep_min);
  nvs.putUChar("rest_mode", settings.rest_mode);
  nvs.putString("tz", settings.time_zone);
  nvs.putBool("upd_look", settings.update_look);
  nvs.putUChar("lang", settings.lang);
  nvs.end();
  dirty_since = 0;
}

void settings_touch() {
  dirty_since = millis();
  if (dirty_since == 0) dirty_since = 1;
}

static void usage_save() {
  if (erased) return;
  nvs.begin(NS, false);
  nvs.putULong("run_min", run_minutes);
  nvs.end();
  run_unsaved_min = 0;
}

void settings_loop() {
  if (dirty_since && (uint32_t)(millis() - dirty_since) >= SAVE_DELAY_MS) settings_save();
  if (run_unsaved_min >= RUN_SAVE_EVERY_MIN) usage_save();
}

// Everything in the settings partition is wiped, not only marked as gone: the storage library's own "clear" leaves
// the old bytes (Wi-Fi password, access code) in flash until it happens to reuse that page, where anyone with a USB
// cable could read them from a tower that was sold or thrown away. From here until the restart that follows nothing
// can be stored any more, by this firmware or by the Wi-Fi library.
void settings_erase() {
  erased = true;
  dirty_since = 0;
  nvs.begin(NS, false);
  nvs.clear();
  nvs.end();
  nvs_flash_deinit();
  esp_err_t e = nvs_flash_erase();
  Serial.printf("[Settings] Storage wiped: %s\n", esp_err_to_name(e));
  // After a crash the system leaves a copy of every task's stack in a partition of its own, and what was typed or read
  // at that moment can be in it. It goes as well.
  const esp_partition_t *dump = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
  if (dump) Serial.printf("[Settings] Crash record wiped: %s\n", esp_err_to_name(esp_partition_erase_range(dump, 0, dump->size)));
}

bool settings_erased() { return erased; }

bool settings_printer_ready() {
  return settings.printer_host[0] && settings.printer_serial[0] && settings.access_code[0];
}

uint32_t usage_minutes() { return run_minutes; }

void usage_add_ms(uint32_t ms) {
  run_ms_pending += ms;
  while (run_ms_pending >= 60000) {
    run_ms_pending -= 60000;
    run_minutes++;
    run_unsaved_min++;
  }
}

void usage_flush() {
  if (run_unsaved_min > 0) usage_save();
}

void usage_reset() {
  run_minutes = 0;
  run_ms_pending = 0;
  usage_save();
}
