// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Everything the user can change, kept in the ESP32's flash (NVS) so it survives a power cut.
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdint.h>

#define FW_NAME     "FumeTower"
#ifdef FAN_DUMMY
#define FW_VERSION  "0.8.1-bench"   // no fan signal is put out (fan.cpp): for trying a bare board
#else
#define FW_VERSION  "0.8.1"
#endif
#define SETUP_AP_NAME "FumeTower-Setup"
#define HOST_NAME   "fumetower"          // http://fumetower.local
// Where new versions are looked for: the files that go with the newest release (tools/make_release.py).
#define UPDATE_FROM "https://github.com/madrobotnet/fumetower/releases/latest/download/"

struct Settings {
  // network
  char wifi_ssid[33];
  char wifi_pass[65];
  // printer (reached over the local network only)
  char printer_host[40];     // IPv4 address as text
  char printer_serial[24];
  char access_code[16];      // the LAN access code shown on the printer's screen
  char printer_name[65];     // a label for the screen; never sent anywhere
  bool verify_cert;          // check that the device answering is a Bambu printer with this serial
  // fan rules (see fan_policy.h)
  uint8_t base_pct;
  uint8_t quiet_max_pct;
  uint8_t purge_min;
  bool manual;               // fan mode; kept across a restart like everything else here
  uint8_t manual_pct;
  bool stall_watch;          // warn when the fan is driven and its tachometer is silent (fan_watch.h)
  int8_t pwm_pin;            // GPIO of the fan's PWM wire; read once at start
  int8_t tach_pin;           // GPIO of the tachometer wire, -1: none; read once at start
  // filter and screen
  uint16_t limit_hours;
  uint8_t brightness;        // 1-3 (ui.h: UI_BRIGHT_MAX)
  uint8_t sleep_min;         // the screen rests after this many minutes without a touch; 0: never (a yes/no until 0.5.1)
  uint8_t rest_mode;         // what it shows then (ui.h: UI_REST_...)
  char time_zone[33];        // a place in TZ_CITIES by its id, "Asia/Seoul"; "-": no clock; "": never chosen (clock.h: clock_city())
  bool update_look;          // look for a new version on GitHub once a day
  uint8_t lang;              // 0 Korean, 1 English (the default; the first-setup screen has both buttons)
};

extern Settings settings;

void settings_load();
void settings_save();          // writes now
void settings_touch();         // writes a few seconds after the last change (for taps on the screen)
void settings_loop();          // call often; carries out the delayed write
void settings_erase();         // back to factory state (run time included); nothing is written after this until the restart
bool settings_erased();        // true after settings_erase(): other modules must not write to flash either
bool settings_printer_ready(); // host, serial and access code are all filled in

// Fan run time since the carbon was last replaced.
uint32_t usage_minutes();
void usage_add_ms(uint32_t ms);   // call with the time the fan has just been turning
void usage_reset();
void usage_flush();                // write the counted minutes now (called when the fan stops)

#endif
