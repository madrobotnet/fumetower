// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC preview of the screens: draws them with the same ui.c and fonts as the firmware into a memory
// buffer and saves each as a PPM picture. Not a test of the hardware; it shows layout and texts.
#include "lvgl.h"
#include "../src/ui.h"
#include "../src/clock_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 800
#define H 480
static uint8_t buf[W * H * 2];
static uint16_t frame[W * H];
static long drawn;                       // pixels sent to the panel since it was last set to zero

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  uint16_t *p = (uint16_t *)px;
  drawn += (long)(a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1);
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) frame[y * W + x] = *p++;
  lv_display_flush_ready(d);
}

static void run(int ms) { for (int t = 0; t < ms; t += 5) { lv_tick_inc(5); lv_timer_handler(); } }

static void save(const char *name) {
  char path[256];
  run(200);
  snprintf(path, sizeof path, "sim/out/%s.ppm", name);
  FILE *f = fopen(path, "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < W * H; i++) {             // RGB565 as the panel shows it: 5, 6 and 5 bits
    uint16_t c = frame[i];
    uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

static ui_state_t base(int lang) {
  ui_state_t s;
  memset(&s, 0, sizeof s);
  s.wifi_connected = true; strcpy(s.wifi_ssid, "home"); strcpy(s.ip, "192.0.2.10");
  s.printer_set = true; s.printer_online = true; s.printing = true; strcpy(s.printer_name, "X2D");
  s.exhaust_pct = 60; s.fan_pct = 45; s.fan_rpm = 1940; s.manual_pct = 60;
  s.run_minutes = 42 * 60; s.limit_hours = 200; s.brightness = 2; s.sleep_min = 5; s.lang = lang;
  s.progress_pct = 37; s.remaining_min = 72;
  strcpy(s.ap_name, "FumeTower-Setup");
  strcpy(s.web_pass, "t4hw9nce");
  s.tz = tz_find(lang ? "America/Los_Angeles" : "Asia/Seoul"); s.utc_min = 29717523;      // 3 July 2026, 04:03 world time
  return s;
}

int main(void) {
  lv_init();
  lv_display_t *d = lv_display_create(W, H);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, flush);
  ui_init(NULL);
  const char *L[2] = {"ko", "en"};
  char name[64];
  for (int lang = 0; lang < 2; lang++) {
    ui_state_t s = base(lang);
    ui_show_page(UI_PAGE_HOME); ui_update(&s); snprintf(name, 64, "home_printing_%s", L[lang]); save(name);
    ui_state_t idle = s; idle.printing = false; idle.fan_pct = 0; idle.fan_rpm = 0; idle.exhaust_pct = 0; idle.progress_pct = -1; idle.remaining_min = -1;
    ui_update(&idle); snprintf(name, 64, "home_idle_%s", L[lang]); save(name);
    ui_state_t due = s; due.run_minutes = 204 * 60; ui_update(&due); snprintf(name, 64, "home_due_%s", L[lang]); save(name);
    ui_state_t lost = s; lost.wifi_connected = false; lost.printer_online = false; lost.printing = false;
    strcpy(lost.printer_name, "madrobot X2D in the study"); ui_update(&lost); snprintf(name, 64, "home_nowifi_%s", L[lang]); save(name);
    ui_state_t longname = s; strcpy(longname.printer_name, "madrobot X2D"); ui_update(&longname); snprintf(name, 64, "home_longname_%s", L[lang]); save(name);
    ui_state_t stall = s; stall.fan_stalled = true; stall.fan_rpm = 0; ui_update(&stall); snprintf(name, 64, "home_stalled_%s", L[lang]); save(name);
    ui_show_page(UI_PAGE_FAN); ui_update(&s); snprintf(name, 64, "fan_auto_%s", L[lang]); save(name);
    ui_state_t man = s; man.manual = true; man.manual_pct = 75; man.fan_pct = 75;
    ui_update(&man); snprintf(name, 64, "fan_manual_%s", L[lang]); save(name);
    ui_show_page(UI_PAGE_FILTER); ui_update(&s); snprintf(name, 64, "filter_%s", L[lang]); save(name);
    ui_filter_ask_reset(true); snprintf(name, 64, "filter_ask_%s", L[lang]); save(name);
    ui_filter_ask_reset(false); ui_update(&due); snprintf(name, 64, "filter_due_%s", L[lang]); save(name);
    ui_show_page(UI_PAGE_SETUP); ui_update(&s); snprintf(name, 64, "setup_%s", L[lang]); save(name);
    ui_show_info(true); snprintf(name, 64, "info_%s", L[lang]); save(name);
    ui_info_ask_new_password(true); snprintf(name, 64, "info_newpw_%s", L[lang]); save(name);
    ui_info_ask_new_password(false);
    ui_state_t own = s; own.web_pass[0] = 0; ui_update(&own); snprintf(name, 64, "info_own_%s", L[lang]); save(name);
    ui_update(&s);
    ui_state_t away = s; away.wifi_connected = false; away.ip[0] = 0; away.ap_up = true; strcpy(away.ap_pass, "k7m2-pq9x-t4hw");
    ui_update(&away); snprintf(name, 64, "info_ap_%s", L[lang]); save(name);   // the saved Wi-Fi is out of reach
    ui_update(&s);
    ui_show_info(false);
    ui_state_t first = s; first.setup_mode = true; first.wifi_connected = false; first.printer_set = false;
    first.ap_up = true; strcpy(first.ap_pass, "k7m2-pq9x-t4hw");
    ui_update(&first); snprintf(name, 64, "first_setup_%s", L[lang]); save(name);
    ui_update(&s);
    // the resting screen in each of its states
    ui_show_saver(true); snprintf(name, 64, "saver_print_%s", L[lang]); save(name);
    ui_state_t v = s; v.tz = -1; ui_update(&v); snprintf(name, 64, "saver_print_noclock_%s", L[lang]); save(name);
    v = s; v.paused = true; ui_update(&v); snprintf(name, 64, "saver_paused_%s", L[lang]); save(name);
    v = idle; v.purge_left_min = 7; v.fan_pct = 30; ui_update(&v); snprintf(name, 64, "saver_done_%s", L[lang]); save(name);
    v.print_failed = true; ui_update(&v); snprintf(name, 64, "saver_failed_%s", L[lang]); save(name);
    ui_update(&idle); snprintf(name, 64, "saver_idle_%s", L[lang]); save(name);
    v = idle; v.tz = -1; ui_update(&v); snprintf(name, 64, "saver_idle_noclock_%s", L[lang]); save(name);
    v = idle; v.printer_online = false; ui_update(&v); snprintf(name, 64, "saver_offline_%s", L[lang]); save(name);
    v = idle; v.run_minutes = 204 * 60; ui_update(&v); snprintf(name, 64, "saver_due_%s", L[lang]); save(name);
    ui_update(&stall); snprintf(name, 64, "saver_stalled_%s", L[lang]); save(name);
    ui_show_saver(false); ui_update(&s);
    ui_show_page(UI_PAGE_SETUP);
    ui_show_rest(true); snprintf(name, 64, "rest_%s", L[lang]); save(name);
    v = s; v.rest_mode = UI_REST_NIGHT; v.tz = -1; ui_update(&v); snprintf(name, 64, "rest_night_notime_%s", L[lang]); save(name);
    ui_show_rest(false); ui_update(&s);
    ui_show_zones(true); snprintf(name, 64, "zones_%s", L[lang]); save(name);
    v = s; v.tz = -1; v.utc_min = 0; ui_update(&v); snprintf(name, 64, "zones_notime_%s", L[lang]); save(name);
    ui_show_zones(false); snprintf(name, 64, "setup_noclock_%s", L[lang]); save(name); ui_update(&s);
    ui_state_t w = s; w.wifi_n = 5;
    const char *names[5] = {"home", "\xEC\x9A\xB0\xEB\xA6\xAC\xEC\xA7\x91 5G", "Cafe-Guest", "printer-room", "AP-2F"};
    for (int i = 0; i < 5; i++) { strcpy(w.wifi_list[i].ssid, names[i]); w.wifi_list[i].bars = 3 - i / 2; w.wifi_list[i].secured = i != 2; }
    ui_update(&w); ui_show_page(UI_PAGE_SETUP); ui_show_wifi(true); snprintf(name, 64, "wifi_list_%s", L[lang]); save(name);
    ui_wifi_preview(1, "home", "hunter2-wifi"); snprintf(name, 64, "wifi_pass_%s", L[lang]); save(name);
    w.wifi_join = UI_JOIN_FAILED; w.wifi_why = UI_WHY_PASSWORD; ui_update(&w); ui_wifi_preview(2, "home", "hunter2-wifi"); snprintf(name, 64, "wifi_fail_%s", L[lang]); save(name);
    w.wifi_why = UI_WHY_NOT_FOUND; ui_update(&w); snprintf(name, 64, "wifi_fail_gone_%s", L[lang]); save(name);
    w.wifi_why = UI_WHY_UNKNOWN; ui_update(&w); snprintf(name, 64, "wifi_fail_other_%s", L[lang]); save(name);
    w.wifi_join = UI_JOIN_OK; ui_update(&w); snprintf(name, 64, "wifi_ok_%s", L[lang]); save(name);
    ui_show_wifi(false); ui_update(&s);

    // adding a printer on the screen
    ui_state_t pr = s; pr.prn_n = 3;
    const char *pn[3] = {"Workshop X2D", "", lang ? "Study P1S" : "\xec\x84\x9c\xec\x9e\xac P1S"};
    const char *pm[3] = {"N7", "C12", "C11"};
    for (int i = 0; i < 3; i++) { snprintf(pr.prn_list[i].serial, 24, "00M00A00000000%d", i); strcpy(pr.prn_list[i].name, pn[i]); strcpy(pr.prn_list[i].model, pm[i]); }
    pr.prn_list[0].saved = true;
    ui_update(&pr); ui_show_info(true); snprintf(name, 64, "prn_card_%s", L[lang]); save(name);
    ui_info_ask_forget(true); snprintf(name, 64, "prn_card_forget_%s", L[lang]); save(name);
    ui_info_ask_forget(false);
    ui_show_info(false);
    ui_show_printers(true); snprintf(name, 64, "prn_list_%s", L[lang]); save(name);
    ui_printer_preview(3, "00M00A000000002", pn[2], ""); snprintf(name, 64, "prn_ask_%s", L[lang]); save(name);
    ui_printer_preview(1, "00M00A000000002", pn[2], "1a2b3c4d"); snprintf(name, 64, "prn_code_%s", L[lang]); save(name);
    pr.prn_add = UI_ADD_TRYING; ui_update(&pr); ui_printer_preview(2, "00M00A000000002", pn[2], "1a2b3c4d"); snprintf(name, 64, "prn_trying_%s", L[lang]); save(name);
    pr.prn_add = UI_ADD_FAILED; pr.prn_why = UI_ADD_WHY_CODE; ui_update(&pr); snprintf(name, 64, "prn_fail_code_%s", L[lang]); save(name);
    pr.prn_why = UI_ADD_WHY_NOT_PRINTER; ui_update(&pr); snprintf(name, 64, "prn_fail_cert_%s", L[lang]); save(name);
    pr.prn_why = UI_ADD_WHY_NO_ANSWER; ui_update(&pr); snprintf(name, 64, "prn_fail_none_%s", L[lang]); save(name);
    pr.prn_add = UI_ADD_OK; ui_update(&pr); snprintf(name, 64, "prn_ok_%s", L[lang]); save(name);
    ui_printer_preview(0, "", "", ""); pr.prn_n = 0; pr.prn_add = UI_ADD_IDLE; ui_update(&pr); snprintf(name, 64, "prn_none_%s", L[lang]); save(name);
    ui_state_t none = s; none.printer_set = false; ui_show_printers(false); ui_update(&none); ui_show_info(true); snprintf(name, 64, "prn_card_unset_%s", L[lang]); save(name);
    ui_show_info(false); ui_update(&s);
    ui_state_t u = s; u.printing = false; strcpy(u.upd_version, "0.9.0"); ui_show_page(UI_PAGE_HOME);
    u.upd = UI_UPD_ASK; ui_update(&u); snprintf(name, 64, "upd_ask_%s", L[lang]); save(name);
    u.upd_file = true; ui_update(&u); snprintf(name, 64, "upd_askfile_%s", L[lang]); save(name);
    u.upd = UI_UPD_LOADING; u.upd_pct = 1; ui_update(&u); snprintf(name, 64, "upd_loadfile_%s", L[lang]); save(name);
    u.upd_file = false; u.upd_pct = 46; ui_update(&u); snprintf(name, 64, "upd_load_%s", L[lang]); save(name);
    u.upd = UI_UPD_INSTALLED; ui_update(&u); snprintf(name, 64, "upd_done_%s", L[lang]); save(name);
    u.upd = UI_UPD_FAILED; u.upd_offline = true; ui_update(&u); snprintf(name, 64, "upd_failnet_%s", L[lang]); save(name);
    u.upd_offline = false; ui_update(&u); snprintf(name, 64, "upd_fail_%s", L[lang]); save(name);
    u.upd = UI_UPD_WENT_BACK; ui_update(&u); snprintf(name, 64, "upd_back_%s", L[lang]); save(name);
    ui_update(&s);
  }
  // How much of the screen one small change repaints (the whole screen is 384,000 pixels).
  ui_state_t s = base(0);
  ui_show_page(UI_PAGE_HOME); ui_update(&s); run(200);
  drawn = 0; s.fan_rpm = 1960; ui_update(&s); run(200); printf("repainted for a new rpm figure on the home screen: %ld pixels\n", drawn);
  drawn = 0; s.progress_pct = 38; s.remaining_min = 71; ui_update(&s); run(200); printf("repainted for one more percent of the print: %ld pixels\n", drawn);
  ui_show_saver(true); run(200); drawn = 0; run(1000); printf("repainted in one second of the resting screen while the fan turns: %ld pixels\n", drawn); ui_show_saver(false);
  ui_show_wifi(true); ui_wifi_preview(1, "home", "hunter2"); run(200);
  drawn = 0; ui_wifi_preview(1, "home", "hunter2-"); run(200); printf("repainted for one more character of the password: %ld pixels\n", drawn);
  return 0;
}
