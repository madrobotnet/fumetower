// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// FumeTower: a desk-standing activated-carbon filter for a 3D printer's exhaust line.
// This file ties the parts together:
//   settings      what the user chose, kept in flash
//   net, web      Wi-Fi and the settings page
//   discovery     finds printers on the network
//   printer_link  reads the printer's status over its local MQTT broker
//   fan_policy    decides the fan speed; fan drives it
//   clock         the time of day, from an internet time server
//   alive         restarts the board when one of these stands still
//   update        new firmware from GitHub or from the settings page
//   display, ui   the touch screen
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <WiFi.h>
#include "settings.h"
#include "net.h"
#include "web.h"
#include "web_auth.h"
#include "discovery.h"
#include "printer_link.h"
#include "fan.h"
#include "fan_policy.h"
#include "fan_watch.h"
#include "display.h"
#include "clock.h"
#include "clock_core.h"
#include "alive.h"
#include "state_lock.h"
#include "update.h"

SemaphoreHandle_t state_lock;

static FanPolicy policy;
static FanWatch fan_watch;
static bool fan_stalled = false;
static bool screen_ok = false;

// Taps arrive on the screen's own task. They are queued and applied here on the main loop, so the
// settings are only ever changed from one place.
enum TapKind { TAP_MANUAL, TAP_MANUAL_PCT, TAP_LIMIT, TAP_RESET_RUN, TAP_BRIGHTNESS, TAP_SLEEP, TAP_LANG, TAP_NEW_WEB_PW, TAP_WIFI_SCAN,
               TAP_PRN_SEARCH, TAP_PRN_FORGET, TAP_REST_MODE, TAP_TZ, TAP_UPDATE };
struct Tap { uint8_t kind; int16_t value; };
static QueueHandle_t taps;
// A network to join, typed on the screen. One at a time: a newer one replaces one not yet taken.
struct JoinAsk { char ssid[33]; char pass[65]; };
static QueueHandle_t joins;
// A printer to add, picked on the screen, with the access code typed there. One at a time as well.
struct AddAsk { char serial[24]; char code[16]; };
static QueueHandle_t adds;

static void tap(TapKind k, int v) {
  Tap t = {(uint8_t)k, (int16_t)v};
  xQueueSend(taps, &t, 0);
}

static const ui_actions_t ACTIONS = {
  [](bool manual) { tap(TAP_MANUAL, manual); },
  [](int pct) { tap(TAP_MANUAL_PCT, pct); },
  [](int hours) { tap(TAP_LIMIT, hours); },
  []() { tap(TAP_RESET_RUN, 0); },
  [](int level) { tap(TAP_BRIGHTNESS, level); },
  [](int minutes) { tap(TAP_SLEEP, minutes); },
  [](int lang) { tap(TAP_LANG, lang); },
  []() { tap(TAP_NEW_WEB_PW, 0); },
  []() { tap(TAP_WIFI_SCAN, 0); },
  [](const char *ssid, const char *pass) {
    static JoinAsk a;                       // only the screen's task comes here
    memset(&a, 0, sizeof a);
    strncpy(a.ssid, ssid, sizeof a.ssid - 1);
    strncpy(a.pass, pass, sizeof a.pass - 1);
    xQueueOverwrite(joins, &a);
    memset(&a, 0, sizeof a);
  },
  []() { tap(TAP_PRN_SEARCH, 0); },
  [](const char *serial, const char *code) {
    static AddAsk a;
    memset(&a, 0, sizeof a);
    strncpy(a.serial, serial, sizeof a.serial - 1);
    strncpy(a.code, code, sizeof a.code - 1);
    xQueueOverwrite(adds, &a);
    memset(&a, 0, sizeof a);
  },
  []() { tap(TAP_PRN_FORGET, 0); },
  [](int mode) { tap(TAP_REST_MODE, mode); },
  [](int city) { tap(TAP_TZ, city); },
  [](bool yes) { tap(TAP_UPDATE, yes); },
};

static void add_printer_ask(const char *serial, const char *code);
static void forget_printer();

static bool tapped;               // a tap was applied: the screen is told at once, not at the next quarter second
static void apply_taps() {
  Tap t;
  while (xQueueReceive(taps, &t, 0) == pdTRUE) {
    tapped = true;
    switch (t.kind) {
      case TAP_MANUAL:     settings.manual = t.value != 0; break;
      case TAP_MANUAL_PCT: settings.manual_pct = constrain(t.value, 0, 100); break;
      case TAP_LIMIT:      settings.limit_hours = constrain(t.value, UI_LIMIT_MIN, UI_LIMIT_MAX); break;
      case TAP_RESET_RUN:  usage_reset(); continue;
      case TAP_BRIGHTNESS: settings.brightness = constrain(t.value, 1, UI_BRIGHT_MAX); break;
      case TAP_SLEEP:      settings.sleep_min = constrain(t.value, 0, 30); break;
      case TAP_REST_MODE:  settings.rest_mode = constrain(t.value, 0, UI_REST_COUNT - 1); break;
      case TAP_TZ:
        strncpy(settings.time_zone, t.value >= 0 && t.value < TZ_CITY_N ? TZ_CITIES[t.value].id : "-", sizeof settings.time_zone - 1);
        break;
      // The language is written at once: it is chosen on the very first screen, and the power
      // may well be pulled soon after.
      case TAP_LANG:       settings.lang = t.value ? 1 : 0; settings_save(); continue;
      case TAP_NEW_WEB_PW: auth.regenerate(); continue;      // web_auth_loop() writes it to flash
      case TAP_WIFI_SCAN:  net_scan(); continue;
      case TAP_PRN_SEARCH: discovery_search(); continue;
      case TAP_PRN_FORGET: forget_printer(); continue;
      case TAP_UPDATE:     update_answer(t.value != 0); continue;
    }
    settings_touch();        // written to flash a few seconds after the last tap
  }
  static JoinAsk ask;
  if (xQueueReceive(joins, &ask, 0) == pdTRUE) {
    net_join(ask.ssid, ask.pass);
    memset(&ask, 0, sizeof ask);
  }
  static AddAsk add;
  if (xQueueReceive(adds, &add, 0) == pdTRUE) {
    add_printer_ask(add.serial, add.code);
    tapped = true;
    memset(&add, 0, sizeof add);
  }
}

// An address the printer announced, being tried. It is kept apart from the settings so that
// nothing else that saves them (a tap on the screen, the web page) can write it to flash before
// a connection to it has worked.
static char trial_host[sizeof settings.printer_host] = "";

static void configure_link() {
  printer_link_configure(trial_host[0] ? trial_host : settings.printer_host, settings.printer_serial,
                         settings.access_code, settings.verify_cert);
}

// A printer picked on the screen. Like a Wi-Fi network joined there, it is tried first and written to the settings
// only when the printer has accepted the access code; until then the saved printer stays the saved one.
//  - The printer comes from the announcements on the network, which anything there can fake. So the certificate check
//    is always on for this: a fake cannot show a certificate issued to that serial number, and the code is not sent.
//  - While it is tried the connection to the saved printer is down (there is one connection).
static struct {
  int state = UI_ADD_IDLE, why = UI_ADD_WHY_NO_ANSWER;
  FoundPrinter printer;
  char code[sizeof settings.access_code];
  uint32_t generation, started;
} adding;
static const uint32_t ADD_GIVE_UP_MS = 30000;

static void add_printer_end(int state, int why) {
  adding.state = state;
  adding.why = why;
  memset(adding.code, 0, sizeof adding.code);
  if (state != UI_ADD_OK) configure_link();          // back to the saved printer (or to none)
  tapped = true;                                     // the screen hears of it at once
}

static void add_printer_ask(const char *serial, const char *code) {
  const FoundPrinter *p = discovery_by_serial(serial);
  if (!p || !net_connected() || strlen(code) >= sizeof adding.code || strlen(p->ip) >= sizeof settings.printer_host) {
    adding.state = UI_ADD_FAILED; adding.why = UI_ADD_WHY_NO_ANSWER;
    return;
  }
  adding.printer = *p;
  strcpy(adding.code, code);
  adding.state = UI_ADD_TRYING;
  adding.started = millis();
  trial_host[0] = 0;
  adding.generation = printer_link_configure(p->ip, p->serial, adding.code, true);
  Serial.println("[Main] Trying a printer picked on the screen");
}

static void add_printer_watch(const LinkStatus &link, uint32_t now) {
  if (adding.state != UI_ADD_TRYING) return;
  if (link.generation == adding.generation) {
    if (link.error == LINK_OK) {                     // the printer took the access code
      strcpy(settings.printer_host, adding.printer.ip);
      strcpy(settings.printer_serial, adding.printer.serial);
      strcpy(settings.access_code, adding.code);
      strncpy(settings.printer_name, adding.printer.name[0] ? adding.printer.name : adding.printer.model, sizeof settings.printer_name - 1);
      settings.printer_name[sizeof settings.printer_name - 1] = 0;
      settings.verify_cert = true;
      settings_save();
      Serial.println("[Main] That printer is now the saved one");
      return add_printer_end(UI_ADD_OK, 0);
    }
    if (link.error == LINK_ERR_ACCESS_CODE) return add_printer_end(UI_ADD_FAILED, UI_ADD_WHY_CODE);
    if (link.error == LINK_ERR_CERTIFICATE) return add_printer_end(UI_ADD_FAILED, UI_ADD_WHY_NOT_PRINTER);
  }
  if ((uint32_t)(now - adding.started) >= ADD_GIVE_UP_MS) add_printer_end(UI_ADD_FAILED, UI_ADD_WHY_NO_ANSWER);
}

static void forget_printer() {
  if (adding.state == UI_ADD_TRYING) add_printer_end(UI_ADD_IDLE, 0);
  settings.printer_host[0] = settings.printer_serial[0] = settings.access_code[0] = settings.printer_name[0] = 0;
  trial_host[0] = 0;
  settings_save();
  configure_link();
  Serial.println("[Main] The saved printer was forgotten (asked for on the screen)");
}

// Printers get their address from the router, and it can change. When the connection has been
// down for a while and the saved printer has just announced itself from another address, try that
// address. Announcements are plain UDP that any device on the network can fake, so:
//  - this is done only while the certificate check is on (a faked address then leads to a refused
//    connection, not to the access code being sent to a stranger);
//  - a working connection is never dropped for an announcement, and an old announcement is ignored;
//  - the new address is written to flash only once a connection to it has succeeded.
static const uint32_t FOLLOW_AFTER_DOWN_MS = 20000;
static const uint32_t FOLLOW_MAX_AGE_MS = 30000;
static const uint32_t TRIAL_GIVE_UP_MS = 60000;   // an announced address that does not answer for this long: back to the saved one
static uint32_t link_down_since = 0;      // 0: connected

static void follow_printer_address(bool link_connected) {
  uint32_t now = millis();
  if (link_connected) {
    link_down_since = 0;
    if (trial_host[0]) {                    // the announced address worked: now it is the saved one
      strcpy(settings.printer_host, trial_host);
      trial_host[0] = 0;
      settings_save();
    }
    return;
  }
  if (!link_down_since) link_down_since = now ? now : 1;
  if (!settings_printer_ready() || !settings.verify_cert) return;
  if (adding.state == UI_ADD_TRYING) return;      // the connection is busy with a printer picked on the screen
  if (trial_host[0] && (uint32_t)(now - link_down_since) >= TRIAL_GIVE_UP_MS) {
    // Nothing answered there as this printer. The announcement may have been wrong or not the
    // printer's own; the saved address gets its turn again.
    Serial.println("[Main] The announced address did not work; back to the saved one");
    trial_host[0] = 0;
    link_down_since = now ? now : 1;
    configure_link();
    return;
  }
  if ((uint32_t)(now - link_down_since) < FOLLOW_AFTER_DOWN_MS) return;
  const FoundPrinter *p = discovery_by_serial(settings.printer_serial);
  const char *current = trial_host[0] ? trial_host : settings.printer_host;
  if (!p || (uint32_t)(now - p->seen_ms) > FOLLOW_MAX_AGE_MS || !strcmp(p->ip, current)) return;
  if (strlen(p->ip) >= sizeof trial_host) return;
  Serial.println("[Main] The printer announced itself from another address; trying it");
  if (!strcmp(p->ip, settings.printer_host)) trial_host[0] = 0;      // back to the saved address
  else strcpy(trial_host, p->ip);
  link_down_since = now ? now : 1;         // give this address the same time before trying anything else
  configure_link();
}

static bool print_goes_on;        // a print, or its air still being cleared: no time for a restart

static void show(const LinkStatus &link) {
  if (!screen_ok) return;
  ui_state_t s;
  memset(&s, 0, sizeof s);                  // the screen compares states byte by byte
  s.setup_mode = net_setup_ap() && !settings.wifi_ssid[0];
  strncpy(s.ap_name, SETUP_AP_NAME, sizeof s.ap_name - 1);
  s.ap_up = net_setup_ap();
  if (s.ap_up) strncpy(s.ap_pass, net_ap_password(), sizeof s.ap_pass - 1);
  s.wifi_connected = net_connected();
  strncpy(s.wifi_ssid, settings.wifi_ssid, sizeof s.wifi_ssid - 1);
  strncpy(s.ip, net_ip(), sizeof s.ip - 1);
  strncpy(s.web_pass, auth.record().shown, sizeof s.web_pass - 1);
  s.printer_set = settings_printer_ready();
  s.printer_online = link.connected;
  s.printing = link.connected && link.printer.active;
  // Without a name the screen says "Printer", not the serial number: screens end up in photos.
  strncpy(s.printer_name, settings.printer_name[0] ? settings.printer_name : "Printer", sizeof s.printer_name - 1);
  s.exhaust_pct = link.connected && link.printer.exhaust_pct > 0 ? link.printer.exhaust_pct : 0;
  s.progress_pct = s.printing ? link.printer.progress_pct : -1;
  s.remaining_min = s.printing ? link.printer.remaining_min : -1;
  s.paused = s.printing && !strcmp(link.printer.gcode_state, "PAUSE");
  s.print_failed = !strcmp(link.printer.gcode_state, "FAILED");
  s.purge_left_min = settings.manual ? 0 : policy.purge_left_min(millis(), settings.purge_min);
  s.fan_pct = fan_pct();
  s.fan_rpm = fan_rpm();
  s.fan_stalled = fan_stalled;
  s.manual = settings.manual;
  s.manual_pct = settings.manual_pct;
  s.run_minutes = usage_minutes();
  s.limit_hours = settings.limit_hours;
  s.brightness = settings.brightness;
  s.sleep_min = settings.sleep_min;
  s.rest_mode = settings.rest_mode;
  s.tz = clock_city();
  s.utc_min = s.tz >= 0 ? clock_utc_min() : 0;
  s.lang = settings.lang;
  const NetFound *nf;
  s.wifi_scanning = net_scanning();
  s.wifi_n = s.wifi_scanning ? 0 : min(net_found(&nf), UI_WIFI_MAX);
  for (int i = 0; i < s.wifi_n; i++) {
    strncpy(s.wifi_list[i].ssid, nf[i].ssid, sizeof s.wifi_list[i].ssid - 1);
    s.wifi_list[i].bars = nf[i].rssi > -60 ? 3 : nf[i].rssi > -72 ? 2 : 1;
    s.wifi_list[i].secured = nf[i].secured;
  }
  s.wifi_join = net_join_state();
  s.wifi_why = net_join_why();
  // Printers heard in the last minute, the saved one first.
  uint32_t now = millis();
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < discovery_count() && s.prn_n < UI_PRN_MAX; i++) {
      const FoundPrinter *p = discovery_at(i);
      bool saved = settings.printer_serial[0] && !strcmp(p->serial, settings.printer_serial);
      if (saved != (pass == 0) || (uint32_t)(now - p->seen_ms) > 60000) continue;
      strncpy(s.prn_list[s.prn_n].serial, p->serial, sizeof s.prn_list[0].serial - 1);
      strncpy(s.prn_list[s.prn_n].name, p->name, sizeof s.prn_list[0].name - 1);
      strncpy(s.prn_list[s.prn_n].model, p->model, sizeof s.prn_list[0].model - 1);
      s.prn_list[s.prn_n].saved = saved;
      s.prn_n++;
    }
  UpdateStatus u;
  update_status(&u);
  // The question waits while a print is going on; what is being installed or went wrong shows at any time.
  s.upd = u.stage == UPDATE_ASK ? (print_goes_on ? UI_UPD_NONE : UI_UPD_ASK) : u.stage == UPDATE_LOADING ? UI_UPD_LOADING
        : u.stage == UPDATE_INSTALLED ? UI_UPD_INSTALLED : u.stage == UPDATE_FAILED ? UI_UPD_FAILED : u.stage == UPDATE_WENT_BACK ? UI_UPD_WENT_BACK : UI_UPD_NONE;
  s.upd_file = u.from_file;
  s.upd_offline = u.why == UPDATE_NO_ANSWER;
  s.upd_pct = u.stage == UPDATE_LOADING ? u.pct : 0;
  if (s.upd != UI_UPD_NONE) strncpy(s.upd_version, u.version, sizeof s.upd_version - 1);
  s.prn_add = adding.state;
  s.prn_why = adding.why;
  display_set_state(&s);
}

// Why the board started, in words: after a restart nobody was watching this is the only trace of it.
const char *restart_reason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_SW:       return alive_restart_reason() ? alive_restart_reason() : "a restart the program asked for";
    case ESP_RST_PANIC:    return "a crash";
    case ESP_RST_INT_WDT:  return "the interrupt watchdog";
    case ESP_RST_TASK_WDT: return "the task watchdog";
    case ESP_RST_WDT:      return "a watchdog";
    case ESP_RST_BROWNOUT: return "low supply voltage";
    case ESP_RST_DEEPSLEEP:return "deep sleep";
    case ESP_RST_EXT:      return "the reset pin";
    default:               return "an unknown cause";
  }
}
// The least fast (internal) memory that was free at any time since the start. The display settings of the Arduino
// core 3 builds leave about 50 KB free after the start, and a moment with nothing left ends in a restart.
uint32_t memory_low_water() { return (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL); }
static void watch_memory(uint32_t now) {
  static uint32_t last, warned = 0xFFFFFFFF;
  uint32_t low = memory_low_water();
  if (low < 12000 && low + 1000 < warned) { warned = low; Serial.printf("[Mem] Fast memory was down to %u bytes\n", (unsigned)low); }
#ifdef FAN_DUMMY
  if ((uint32_t)(now - last) >= 60000) {
    last = now;
    Serial.printf("[Diag] fast memory free %u bytes, least so far %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)low);
    // How much of each task's stack was never used: what is spare there could be given back to the fast memory.
    static const char *TASKS[] = {"ui", "touch", "web", "printer", "loopTask"};
    for (const char *name : TASKS) {
      TaskHandle_t h = xTaskGetHandle(name);
      if (h) Serial.printf("[Diag]   stack of %s: %u bytes never used\n", name, (unsigned)uxTaskGetStackHighWaterMark(h));
    }
  }
#else
  (void)now; (void)last;
#endif
}

void setup() {
  // The fan first: until its PWM pin is driven the fan sees no signal and runs at full speed
  // (that is what a 4-pin fan does). This cannot be avoided during reset, only kept short.
  state_lock = xSemaphoreCreateRecursiveMutex();
  settings_load();
  fan_begin(settings.pwm_pin, settings.tach_pin);
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n%s %s\n", FW_NAME, FW_VERSION);
  alive_begin();
  Serial.printf("[Boot] Started after: %s\n", restart_reason());
  update_begin();
  taps = xQueueCreate(16, sizeof(Tap));
  joins = xQueueCreate(1, sizeof(JoinAsk));
  adds = xQueueCreate(1, sizeof(AddAsk));
  screen_ok = display_begin(&ACTIONS);
  net_begin();
  web_auth_begin();            // after the radio is on: see web_auth.h
  web_begin();
  printer_link_begin();
  configure_link();
#ifdef FAN_DUMMY
  Serial.printf("[Diag] fast memory free after start: %u bytes (largest piece %u)\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
#endif
}

static void pass();

void loop() {
  pass();
  alive_beat(ALIVE_LOOP);
  delay(2);
}

// One pass of the main loop, with the state lock held throughout (the web task waits meanwhile).
static void pass_locked();
static void pass() {
  StateLock hold;
  pass_locked();
}

static void pass_locked() {
  static uint32_t last_tick = 0, last_fan_ms = 0;
  static bool fan_was_on = false;
  net_loop();
  clock_loop(net_connected());
  web_loop();
  discovery_begin();           // does nothing until Wi-Fi is up, and nothing once it is listening
  discovery_loop();
  apply_taps();
  if (web_take_printer_changed()) {
    if (adding.state == UI_ADD_TRYING) { adding.state = UI_ADD_IDLE; memset(adding.code, 0, sizeof adding.code); }   // the web page's word is the later one
    trial_host[0] = 0; link_down_since = 0; configure_link();
  }
  fan_loop();
  settings_loop();

  uint32_t now = millis();
  if ((uint32_t)(now - last_tick) >= 250 || tapped) {
    tapped = false;
    watch_memory(now);
    last_tick = now;
    LinkStatus link;
    printer_link_status(&link);
    add_printer_watch(link, now);
    follow_printer_address(link.connected);

    FanPolicyInput in;
    in.now_ms = now;
    in.manual = settings.manual;
    in.manual_pct = settings.manual_pct;
    in.printer_set = settings_printer_ready();
    in.link_up = link.connected;
    in.printing = link.connected && link.printer.active;
    in.exhaust_pct = link.printer.exhaust_pct;
    in.remaining_min = link.printer.remaining_min;
    in.base_pct = settings.base_pct;
    in.quiet_max_pct = settings.quiet_max_pct;
    in.purge_min = settings.purge_min;
    FanReason why;
    fan_set_target(policy.step(in, &why));
    web_set_fan_reason(why);
    print_goes_on = in.printing || why == FAN_REASON_PRINTING || why == FAN_REASON_HOLD || why == FAN_REASON_PURGE;
    update_loop(print_goes_on, screen_ok, net_connected(), net_connected() || net_setup_ap());

    bool stalled = fan_watch.step(now, fan_pct(), fan_pulses(), settings.stall_watch && fan_has_tach());
    if (stalled != fan_stalled) Serial.println(stalled ? "[Fan] Driven but not turning: check the fan and its cable" : "[Fan] Turning again");
    fan_stalled = stalled;
    web_set_fan_stalled(stalled);

    // Run time counts while the fan is actually being driven.
    bool fan_on = fan_pct() > 0;
    if (fan_on && last_fan_ms) usage_add_ms(now - last_fan_ms);
    if (fan_was_on && !fan_on) usage_flush();     // the fan stopped: keep the minutes counted so far
    fan_was_on = fan_on;
    last_fan_ms = now;
    show(link);
  }
}
