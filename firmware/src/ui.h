// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The four screens (home, fan, filter, setup), the resting screen and the choosers (Wi-Fi networks, printers, time zones), drawn with LVGL 9.
// This file and ui.c know nothing about the board: the firmware (display.cpp, main.cpp) and the
// PC preview (sim/) both feed it a ui_state_t and receive the user's taps through ui_actions_t.
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UI_WIFI_MAX 6
#define UI_PRN_MAX 6
enum { UI_JOIN_IDLE, UI_JOIN_TRYING, UI_JOIN_FAILED, UI_JOIN_OK };
enum { UI_WHY_UNKNOWN, UI_WHY_PASSWORD, UI_WHY_NOT_FOUND };      // what the radio reported while the join failed
enum { UI_ADD_IDLE, UI_ADD_TRYING, UI_ADD_FAILED, UI_ADD_OK };
enum { UI_UPD_NONE, UI_UPD_ASK, UI_UPD_LOADING, UI_UPD_INSTALLED, UI_UPD_FAILED, UI_UPD_WENT_BACK };
enum { UI_ADD_WHY_NO_ANSWER, UI_ADD_WHY_CODE, UI_ADD_WHY_NOT_PRINTER };   // why a printer chosen on the screen was not added

typedef struct {
  bool setup_mode;            // first boot: the device is its own Wi-Fi network and waits for the web form
  char ap_name[33];           // that network's name
  bool ap_up;                 // the setup network is up (also when a saved Wi-Fi cannot be reached)
  char ap_pass[16];           // its password, made up at every start and shown only here
  bool wifi_connected;
  char wifi_ssid[65];
  char ip[16];                // this device's address, for the web page hint
  char web_pass[16];          // the settings page's password while it is the one the tower made; "" once the user chose their own

  bool printer_set;           // a printer is saved in the settings
  bool printer_online;        // connected and reporting
  bool printing;
  char printer_name[65];
  int  exhaust_pct;           // the printer's own exhaust fan, 0-100
  int  progress_pct;          // the print's progress, 0-100; -1: not reported
  int  remaining_min;         // minutes the printer says are left; -1: not reported
  bool paused;                // the print stands still and waits for someone
  bool print_failed;          // the last print ended before it was finished
  int  purge_left_min;        // minutes the fan still runs after a print; 0: it does not

  int  fan_pct;               // what the tower's fan is doing now, 0-100
  int  fan_rpm;               // -1: no tachometer signal configured
  bool fan_stalled;           // driven but not turning (fan_watch.h): the home tile turns amber
  bool manual;                // fan mode
  int  manual_pct;            // the speed chosen in manual mode

  uint32_t run_minutes;       // fan run time since the carbon was last replaced
  int  limit_hours;           // replace-after limit

  int  brightness;            // 1 to UI_BRIGHT_MAX
  int  sleep_min;             // the screen rests after this many minutes without a touch; 0: never
  int  rest_mode;             // what it shows then: UI_REST_...
  int  tz;                    // the chosen place in TZ_CITIES (clock_core.h); -1: none, no clock is shown
  uint32_t utc_min;           // world time in minutes since 1970; 0: not known (yet)
  int  lang;                  // 0 Korean, 1 English

  // joining a Wi-Fi network on the screen
  bool wifi_scanning;         // a search is running
  int  wifi_n;                // networks found, strongest first
  struct { char ssid[33]; int8_t bars; bool secured; } wifi_list[UI_WIFI_MAX];   // bars: 1-3
  int  wifi_join;             // UI_JOIN_...
  int  wifi_why;              // after UI_JOIN_FAILED: UI_WHY_...

  // adding a printer on the screen: the printers that announce themselves on the network
  int  prn_n;
  struct { char serial[24]; char name[65]; char model[16]; bool saved; } prn_list[UI_PRN_MAX];   // saved: the one in the settings
  int  prn_add;               // UI_ADD_...
  int  prn_why;               // after UI_ADD_FAILED: UI_ADD_WHY_...

  // new firmware (update.h): a card over everything but the resting screen
  int  upd;                   // UI_UPD_...
  bool upd_file;              // it was sent to the settings page; otherwise it is from GitHub
  bool upd_offline;           // after UI_UPD_FAILED: the download did not come through
  int  upd_pct;               // while UI_UPD_LOADING
  char upd_version[32];
} ui_state_t;

// Called from the LVGL thread when the user taps something. The firmware stores the value and
// reports it back through the next ui_update().
typedef struct {
  void (*set_manual)(bool manual);
  void (*set_manual_pct)(int pct);
  void (*set_limit_hours)(int hours);
  void (*reset_run_time)(void);
  void (*set_brightness)(int level);
  void (*set_sleep_min)(int minutes);   // one of UI_SLEEP_CHOICES
  void (*set_lang)(int lang);
  void (*new_web_password)(void);   // make a new password for the settings page (it then shows in web_pass)
  void (*wifi_scan)(void);          // look for networks; the answer comes in wifi_list
  void (*wifi_join)(const char *ssid, const char *pass);   // try this network; the answer comes in wifi_join. pass "" for an open one
  void (*printer_search)(void);     // ask printers on the network to announce themselves; they show up in prn_list
  void (*printer_add)(const char *serial, const char *code);   // try this printer with this access code; the answer comes in prn_add. Saved only if it works
  void (*printer_forget)(void);     // forget the saved printer
  void (*set_rest_mode)(int mode);  // UI_REST_...
  void (*set_tz)(int city);         // an index in TZ_CITIES, or -1 for no clock
  void (*update_answer)(bool yes);  // install the new firmware, or not now; also closes a message about it
} ui_actions_t;

enum { UI_REST_SAVER, UI_REST_NIGHT, UI_REST_OFF, UI_REST_COUNT };   // the icon and the state, dimmed; the same, but dark at night; dark
enum { UI_PAGE_HOME, UI_PAGE_FAN, UI_PAGE_FILTER, UI_PAGE_SETUP, UI_PAGE_COUNT };

#define UI_LIMIT_MIN   50
#define UI_LIMIT_MAX   500
#define UI_LIMIT_STEP  50
#define UI_BRIGHT_MAX 3     // three levels (five until the first board test): see the backlight notes in display.cpp
#define UI_SLEEP_N 5
static const int UI_SLEEP_CHOICES[UI_SLEEP_N] = {0, 1, 5, 10, 30};

void ui_init(const ui_actions_t *actions);
void ui_update(const ui_state_t *state);     // call from the LVGL thread whenever the state changed
void ui_show_page(int page);
void ui_filter_ask_reset(bool asking);       // the "reset run time?" question (also used by the preview)
void ui_show_info(bool show);                // the "set it on the web page" card
void ui_info_ask_new_password(bool asking);  // its "tap again to change it" step (also used by the preview)
void ui_show_saver(bool show);               // the resting screen: the icon, what the printer is doing, the carbon. A touch closes it
bool ui_saver_on(void);
int  ui_local_minute(const ui_state_t *s);   // the time at the chosen place as a minute of the day, or -1 when it is not known
void ui_show_rest(bool show);                // the card that sets when and how the screen rests
void ui_show_zones(bool show);               // the time zone chooser
void ui_show_wifi(bool show);                // the Wi-Fi chooser (asks for a search when it opens)
void ui_wifi_preview(int view, const char *ssid, const char *typed);   // for the preview: 0 list, 1 password, 2 result
void ui_show_printers(bool show);            // the same chooser for printers on the network (asks for a search when it opens)
void ui_printer_preview(int view, const char *serial, const char *name, const char *typed);   // for the preview: 0 list, 1 access code, 2 result, 3 "replace?"
void ui_info_ask_forget(bool asking);        // the info card's "tap again to forget the printer" step (also used by the preview)

#ifdef __cplusplus
}
#endif
#endif
