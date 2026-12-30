// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The screens, drawn with LVGL 9 (see ui.h). Layout follows the "v2" design: bento tiles,
// a 270 degree ring gauge, big numerals, and tiles that change colour with the state.
// 0.6.0: the home screen shows the print's progress, every control on the fan page works in both
// modes, the filter page has a ring, a standby view opens after a minute without a touch, Wi-Fi can
// be joined on the screen, and the accent is the green of the tower's drawer.
// Everything is flat colour: no shadows, blur, gradients or full-screen animation, because this
// board redraws a full 800 x 480 frame only about 10-25 times a second.
#include "ui.h"
#include "ui_strings.h"
#include "ui_icons.h"
#include "clock_core.h"
#include "lvgl.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(font_kr_18)
LV_FONT_DECLARE(font_kr_22)
LV_FONT_DECLARE(font_kr_28)
LV_FONT_DECLARE(font_num_28)
LV_FONT_DECLARE(font_num_56)
LV_FONT_DECLARE(font_num_88)
LV_FONT_DECLARE(font_num_104)
LV_FONT_DECLARE(font_icon_24)
LV_FONT_DECLARE(font_icon_28)
LV_FONT_DECLARE(font_icon_36)
LV_FONT_DECLARE(font_kr_60)
LV_FONT_DECLARE(font_name_28)
LV_IMAGE_DECLARE(ui_mark);

// ---- colours (RGB888; the panel shows RGB565)
#define C_GROUND   0x0B0D0E
#define C_TILE     0x161A1D
#define C_CTRL     0x232A2E
#define C_CTRL_HI  0x2E373C      // a control while pressed
#define C_CTRL_OFF 0x1B2023      // a control that cannot be used now
#define C_TRACK    0x2A3136
#define C_TEXT     0xEEF2F3
#define C_TEXT2    0xA3AEB4
#define C_TEXT_OFF 0x5C666B
// The accent: the avocado green of the tower's drawer, lightened for a dark ground (mint until 0.5.1).
#define C_ACC     0xB4CF6A
#define C_ACC_HI  0x9CB658      // while pressed
#define C_ACC_DIM 0x7F944B      // the ring in auto mode on the fan page
#define C_ON_ACC  0x1A2407      // text on the accent
#define C_ACC_BG  0x181F10      // tile while the fan runs
#define C_ACC_TRK 0x2D391C
#define C_AMBER    0xFF9A4D
#define C_RED      0xFF6B5E      // something is cut off: no Wi-Fi
#define C_AMBER_BG 0x2B1D10      // tile when the carbon is due
#define C_AMBER_TRK 0x4A3320
#define C_IDLE_DOT 0x869197

// Corner radii are concentric (the nested corner rule): a rounded shape inside a rounded shape does not copy its
// radius. Its corner shares the centre of the outer one:
//     inner = outer - gap                    while the gap is at most half the outer radius
//     half the outer radius, easing back to the shape's own radius, as the gap grows to twice the outer radius
//     the shape's own radius                 beyond that, where the two corners are no longer read as a pair
// box() works this out from where a shape sits in its parent (NESTED), so moving or resizing something keeps the
// corners right without touching a number. With these values: tiles 28; a row 8 px inside a tile 20; a control
// 16 px or more inside 14; a button 4 px inside a 14 px well 10. Pills and circles are what they are and give
// their radius as a plain number.
#define R_TILE 28       // a tile on the ground: nothing rounded around it
#define R_CTRL 20       // a control on the ground (the chooser's top buttons and its text field)
#define R_IN   14       // a control's own radius, used once it sits deep enough inside a tile
#define NESTED(own) (-(own))                    // "work the radius out from the parent; this is my own"
static int nested_radius(int outer, int gap, int own) {
  if (outer <= 0) return own;
  if (2 * gap <= outer) return outer - gap;
  if (gap >= 2 * outer) return own;
  float t = (gap - outer / 2.0f) / (outer * 1.5f), eased = t * t * (3 - 2 * t);
  return (int)(outer / 2.0f + (own - outer / 2.0f) * eased + 0.5f);
}
#define SEGS 10

static const ui_actions_t *act;
static ui_state_t st;                 // the last state drawn
static bool have_state;
static int cur_page = UI_PAGE_HOME;
static bool asking_reset;
static bool asking_new_pw;
static bool saver_on;
static int z_page;                     // the page of places the time zone chooser shows
// One chooser serves two purposes: joining a Wi-Fi network and adding a printer. Both are "pick one from what was
// found, type its secret, wait for the answer", so they share the list, the keyboard and the result card.
enum { W_LIST, W_PASS, W_WAIT, W_ASK };          // W_ASK: "replace the current printer?" (printers only)
enum { PICK_WIFI, PICK_PRN };
static int w_view = W_LIST, w_what = PICK_WIFI;
static bool w_open, w_sent;            // w_sent: a join was asked for and the firmware has not said "trying" yet
static char w_ssid[33], w_pw[65];
static char p_serial[24], p_name[65];  // the printer picked from the list
static bool asking_forget;             // the info card's "tap again to forget the printer"
static int kb_mode;                    // 0 lower, 1 upper, 2 signs

static lv_obj_t *rail, *nav_btn[UI_PAGE_COUNT], *nav_icon[UI_PAGE_COUNT], *nav_text[UI_PAGE_COUNT];
static lv_obj_t *page[UI_PAGE_COUNT], *first_setup;
// home
static lv_obj_t *h_hero, *h_title, *h_chip, *h_arc, *h_num, *h_rpm, *h_why;
static lv_obj_t *h_dot, *h_pname, *h_wifi_icon, *h_pstate, *h_bar, *h_bar_fill, *h_pct, *h_remain, *h_pinfo;
static lv_obj_t *h_flt, *h_flt_title, *h_flt_num, *h_flt_unit, *h_flt_seg[SEGS], *h_flt_note;
// fan
static lv_obj_t *f_title, *f_mode, *f_arc, *f_num, *f_dec, *f_inc, *f_dec_i, *f_inc_i;
static lv_obj_t *f_auto, *f_auto_t, *f_manual, *f_manual_t, *f_pre_title, *f_pre[5], *f_pre_t[5], *f_note;
// filter
static lv_obj_t *c_hero, *c_title, *c_arc, *c_num, *c_unit, *c_note, *c_sub;
static lv_obj_t *c_lim_title, *c_lim_num, *c_lim_unit, *c_done, *c_done_i, *c_done_t, *c_ask, *c_ask_t, *c_cancel_t, *c_reset_t;
// setup
static lv_obj_t *s_wifi_name, *s_wifi_dot, *s_wifi_state, *s_prn_title, *s_prn_name, *s_prn_dot, *s_prn_state;
static lv_obj_t *s_bri_title, *s_bri_seg[UI_BRIGHT_MAX], *s_rest_title, *s_rest_name, *s_rest_state, *s_clk_title, *s_clk_name, *s_clk_state;
static lv_obj_t *s_lang_title, *s_ko, *s_ko_t, *s_en, *s_en_t;
// info card and first-setup page
static lv_obj_t *info, *i_title, *i_body, *i_url, *i_pass, *i_web, *i_new, *i_new_t, *i_close_t, *i_find_t, *i_forget, *i_forget_t, *i_now;
static lv_obj_t *fs_title, *fs_1, *fs_ap, *fs_pw, *fs_2, *fs_url, *fs_3, *fs_ko, *fs_ko_t, *fs_en, *fs_en_t, *fs_here_t;
// the card that sets when and how the screen rests
static lv_obj_t *rest, *r_title, *r_when, *r_after[UI_SLEEP_N], *r_after_t[UI_SLEEP_N], *r_how, *r_mode[UI_REST_COUNT], *r_mode_t[UI_REST_COUNT], *r_note, *r_show, *r_show_t, *r_close_t;
// the time zone chooser
#define ZONE_ROWS 5
#define ZONES_A_PAGE (2 * ZONE_ROWS)
static lv_obj_t *zones, *z_title, *z_status, *z_none, *z_none_t, *z_close_t, *z_row[ZONES_A_PAGE], *z_name[ZONES_A_PAGE], *z_time[ZONES_A_PAGE], *z_prev, *z_prev_t, *z_next, *z_next_t, *z_pages;
// the resting screen
static lv_obj_t *saver, *sv_move, *sv_track, *sv_clip, *sv_fill, *sv_air[3], *sv_row, *sv_num, *sv_unit, *sv_word, *sv_l1, *sv_l2, *sv_l3;
static lv_timer_t *sv_air_timer, *sv_move_timer;
// Wi-Fi chooser
static lv_obj_t *wifi, *w_list, *w_title, *w_status, *w_rescan_t, *w_close_t, *w_row[UI_WIFI_MAX], *w_row_name[UI_WIFI_MAX], *w_row_note[UI_WIFI_MAX], *w_row_bar[UI_WIFI_MAX][3];
static lv_obj_t *w_pass, *w_back_t, *w_name, *w_sub, *w_join, *w_join_t, *w_field, *w_keys;
// new firmware
static lv_obj_t *upd, *u_name, *u_msg, *u_bar, *u_fill, *u_pct, *u_no, *u_no_t, *u_yes, *u_yes_t;
static lv_obj_t *w_wait, *w_msg, *w_wait_name, *w_wait_btn, *w_wait_btn_t, *w_wait_no, *w_wait_no_t;

static const int PRESET[5] = {0, 25, 50, 75, 100};

static const char *T(int id) { return UI_TEXT[id][st.lang == 1 ? 1 : 0]; }

// ---------------------------------------------------------------- small builders
static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t color) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  if (radius < 0) {                                  // NESTED: the gap is the distance to the parent's nearest edge
    // The size the parent was given: its measured size is not known until LVGL has laid it out.
    int pw = lv_obj_get_style_width(parent, 0), ph = lv_obj_get_style_height(parent, 0);
    int gx = LV_MIN(x, pw - x - w), gy = LV_MIN(y, ph - y - h);
    radius = nested_radius(lv_obj_get_style_radius(parent, 0), LV_MAX(0, LV_MIN(gx, gy)), -radius);
  }
  lv_obj_set_style_radius(o, radius, 0);
  lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return o;
}

static lv_obj_t *group(lv_obj_t *parent, int x, int y, int w, int h) {       // invisible container
  lv_obj_t *o = box(parent, x, y, w, h, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  return o;
}

static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int x, int y) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
  lv_obj_set_pos(l, x, y);
  lv_label_set_text(l, "");
  return l;
}

// LVGL redraws an object whenever a text or a style is set, also when the new value is the old one. draw() below
// sets everything on every change of state, so without a check one changed number would repaint the whole screen
// (and each key of the keyboard too). These setters remember what they last set and do nothing when it is the same.
enum { K_TEXT_COLOR, K_BG, K_BG_PRESSED, K_ARC_MAIN, K_ARC_IND, K_ARC_IND_OPA, K_FONT, K_WIDTH, K_ALIGN };
static struct { const void *o; uint8_t key; uint32_t v; } memo[512];
static int memo_n;
static bool same(const void *o, int key, uint32_t v) {
  for (int i = 0; i < memo_n; i++)
    if (memo[i].o == o && memo[i].key == key) {
      if (memo[i].v == v) return true;
      memo[i].v = v;
      return false;
    }
  if (memo_n < (int)(sizeof memo / sizeof memo[0])) { memo[memo_n].o = o; memo[memo_n].key = (uint8_t)key; memo[memo_n].v = v; memo_n++; }
  return false;                                   // a full table only costs the saving, never a wrong picture
}

static void set_color(lv_obj_t *o, uint32_t color) { if (!same(o, K_TEXT_COLOR, color)) lv_obj_set_style_text_color(o, lv_color_hex(color), 0); }
static void set_bg(lv_obj_t *o, uint32_t color) { if (!same(o, K_BG, color)) lv_obj_set_style_bg_color(o, lv_color_hex(color), 0); }
static void set_bg_pressed(lv_obj_t *o, uint32_t color) { if (!same(o, K_BG_PRESSED, color)) lv_obj_set_style_bg_color(o, lv_color_hex(color), LV_STATE_PRESSED); }
static void arc_color(lv_obj_t *o, lv_part_t part, uint32_t color) {
  if (!same(o, part == LV_PART_MAIN ? K_ARC_MAIN : K_ARC_IND, color)) lv_obj_set_style_arc_color(o, lv_color_hex(color), part);
}
static void arc_ind_opa(lv_obj_t *o, lv_opa_t opa) { if (!same(o, K_ARC_IND_OPA, opa)) lv_obj_set_style_arc_opa(o, opa, LV_PART_INDICATOR); }
static void set_font(lv_obj_t *o, const lv_font_t *f) { if (!same(o, K_FONT, (uint32_t)(uintptr_t)f)) lv_obj_set_style_text_font(o, f, 0); }
static void set_w(lv_obj_t *o, int w) { if (!same(o, K_WIDTH, (uint32_t)w)) lv_obj_set_width(o, w); }
static void align(lv_obj_t *o, lv_align_t a, int x, int y) {
  if (!same(o, K_ALIGN, ((uint32_t)a << 24) | (((uint32_t)x & 0xFFF) << 12) | ((uint32_t)y & 0xFFF))) lv_obj_align(o, a, x, y);
}
static void show_if(lv_obj_t *o, bool on) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) != on) return;          // already so
  if (on) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}
static void label(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s) != 0) lv_label_set_text(l, s); }
static void labelf(lv_obj_t *l, const char *fmt, ...) {
  char b[192];
  va_list ap;
  va_start(ap, fmt);
  lv_vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  label(l, b);
}

// A control the finger presses: gets a lighter colour while held.
static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t color, uint32_t pressed,
                        lv_event_cb_t cb, intptr_t arg) {
  lv_obj_t *o = box(parent, x, y, w, h, radius, color);
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(o, lv_color_hex(pressed), LV_STATE_PRESSED);
  if (cb) lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, (void *)arg);
  return o;
}

static lv_obj_t *centered(lv_obj_t *parent, const lv_font_t *font, uint32_t color) {
  lv_obj_t *l = text(parent, font, color, 0, 0);
  lv_obj_center(l);
  return l;
}

// A number with a small unit after it on the same baseline. Returns the row; *num gets the number label.
static lv_obj_t *number_row(lv_obj_t *parent, const lv_font_t *num_font, const lv_font_t *unit_font, uint32_t unit_color,
                            int gap, lv_obj_t **num, lv_obj_t **unit) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_column(row, gap, 0);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  *num = text(row, num_font, C_TEXT, 0, 0);
  lv_obj_t *u = text(row, unit_font, unit_color, 0, 0);
  lv_obj_set_style_translate_y(u, -(num_font->base_line - unit_font->base_line), 0);
  if (unit) *unit = u;
  return row;
}

static lv_obj_t *ring(lv_obj_t *parent, int x, int y) {
  lv_obj_t *a = lv_arc_create(parent);
  lv_obj_remove_style_all(a);
  lv_obj_set_pos(a, x, y);
  lv_obj_set_size(a, 264, 264);
  lv_arc_set_bg_angles(a, 135, 45);
  lv_arc_set_range(a, 0, 100);
  lv_arc_set_value(a, 0);
  lv_obj_set_style_arc_width(a, 24, LV_PART_MAIN);
  lv_obj_set_style_arc_width(a, 24, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(a, lv_color_hex(C_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, lv_color_hex(C_ACC), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
  return a;
}

static void segments(lv_obj_t *parent, lv_obj_t **seg, int n, int x, int y, int w, int h, int gap) {
  int each = (w - gap * (n - 1)) / n;
  for (int i = 0; i < n; i++) seg[i] = box(parent, x + i * (each + gap), y, each, h, h / 2, C_TRACK);
}

static void enable(lv_obj_t *btn, lv_obj_t *label, bool on) {
  if (on) lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE); else lv_obj_remove_flag(btn, LV_OBJ_FLAG_CLICKABLE);
  set_bg(btn, on ? C_CTRL : C_CTRL_OFF);
  set_color(label, on ? C_TEXT : C_TEXT_OFF);
}

// ---------------------------------------------------------------- events
// A tap that changes a value writes it into the state at once and draws it. It has to draw it itself: when the
// firmware reports the same value back, ui_update() sees nothing new. (Found on the first board, 2026-12-17:
// the brightness changed and its bar stood still. On a busy screen some other change had always redrawn it.)
static void draw(void);
static void redraw(void) { draw(); }
static void on_nav(lv_event_t *e) { ui_show_page((int)(intptr_t)lv_event_get_user_data(e)); }
static void on_mode(lv_event_t *e) { if (act && act->set_manual) act->set_manual((intptr_t)lv_event_get_user_data(e) != 0); }

static void pick_speed(int pct) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  st.manual_pct = pct;                           // a second quick tap counts from here, not from the last report
  if (act && act->set_manual_pct) act->set_manual_pct(pct);
  redraw();
}
// Every speed control works in auto mode too: using one switches to manual, starting from the speed the fan has now.
static void to_manual(void) {
  if (st.manual) return;
  st.manual = true;
  st.manual_pct = st.fan_pct;
  if (act && act->set_manual) act->set_manual(true);
}
static void on_step(lv_event_t *e) { to_manual(); pick_speed((st.manual_pct + 2) / 5 * 5 + (int)(intptr_t)lv_event_get_user_data(e)); }
static void on_preset(lv_event_t *e) { to_manual(); pick_speed(PRESET[(intptr_t)lv_event_get_user_data(e)]); }
static void on_ring(lv_event_t *e) {                 // the ring is turned with a finger, in 5 % steps
  int v = lv_arc_get_value(lv_event_get_target(e));
  to_manual();
  pick_speed((v + 2) / 5 * 5);
}

static void on_limit(lv_event_t *e) {
  int v = st.limit_hours + (int)(intptr_t)lv_event_get_user_data(e);
  if (v < UI_LIMIT_MIN) v = UI_LIMIT_MIN;
  if (v > UI_LIMIT_MAX) v = UI_LIMIT_MAX;
  st.limit_hours = v;
  if (act && act->set_limit_hours) act->set_limit_hours(v);
  redraw();
}
static void on_ask(lv_event_t *e) { ui_filter_ask_reset((intptr_t)lv_event_get_user_data(e) != 0); }
static void on_reset(lv_event_t *e) {
  (void)e;
  if (act && act->reset_run_time) act->reset_run_time();
  ui_filter_ask_reset(false);
}
static void on_bright(lv_event_t *e) {
  int v = st.brightness + (int)(intptr_t)lv_event_get_user_data(e);
  if (v < 1) v = 1;
  if (v > UI_BRIGHT_MAX) v = UI_BRIGHT_MAX;
  st.brightness = v;
  if (act && act->set_brightness) act->set_brightness(v);
  redraw();
}
static void on_sleep(lv_event_t *e) {
  int v = UI_SLEEP_CHOICES[(intptr_t)lv_event_get_user_data(e)];
  st.sleep_min = v;
  if (act && act->set_sleep_min) act->set_sleep_min(v);
  redraw();
}
static void on_lang(lv_event_t *e) { if (act && act->set_lang) act->set_lang((int)(intptr_t)lv_event_get_user_data(e)); }
// The two language buttons are small and, on the first screen, at the very top: a fingertip lands on their lower edge
// or under it (board test, 2026-12-17: taps at y 92 and 115 for buttons that end at y 91). So the box around them
// takes taps too, also some way outside itself, and the half that was hit decides.
static void on_lang_pair(lv_event_t *e) {
  lv_obj_t *pair = lv_event_get_current_target(e);
  lv_indev_t *in = lv_indev_active();
  if (!in || lv_event_get_target(e) != pair) return;      // a tap on a button itself has already been dealt with
  lv_point_t p; lv_indev_get_point(in, &p);
  lv_area_t a; lv_obj_get_coords(pair, &a);
  if (act && act->set_lang) act->set_lang(p.x >= (a.x1 + a.x2) / 2 ? 1 : 0);
}
static void lang_pair(lv_obj_t *pair) {
  lv_obj_add_flag(pair, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(pair, 28);
  lv_obj_add_event_cb(pair, on_lang_pair, LV_EVENT_CLICKED, NULL);
}
static void on_info(lv_event_t *e) { ui_show_info((intptr_t)lv_event_get_user_data(e) != 0); }
// A new password throws the old one away, so it takes two taps.
static void on_new_pw(lv_event_t *e) {
  (void)e;
  if (!asking_new_pw) { ui_info_ask_new_password(true); return; }
  if (act && act->new_web_password) act->new_web_password();
  ui_info_ask_new_password(false);
}

// The answer to "update now?", and the button under a message about an update. The firmware reports back what follows.
static void on_update(lv_event_t *e) {
  bool yes = (intptr_t)lv_event_get_user_data(e) != 0;
  if (act && act->update_answer) act->update_answer(yes);
  if (!yes) { st.upd = UI_UPD_NONE; draw(); }
}

static void on_saver(lv_event_t *e) { (void)e; ui_show_saver(false); }
static void on_rest(lv_event_t *e) { ui_show_rest((intptr_t)lv_event_get_user_data(e) != 0); }
static void on_rest_mode(lv_event_t *e) {
  st.rest_mode = (int)(intptr_t)lv_event_get_user_data(e);
  if (act && act->set_rest_mode) act->set_rest_mode(st.rest_mode);
  draw();
}
static void on_rest_show(lv_event_t *e) { (void)e; ui_show_saver(true); }
static void on_zones(lv_event_t *e) { ui_show_zones((intptr_t)lv_event_get_user_data(e) != 0); }
static int zone_pages(void) { return (TZ_CITY_N + ZONES_A_PAGE - 1) / ZONES_A_PAGE; }
static void on_zone_page(lv_event_t *e) {
  int to = z_page + (int)(intptr_t)lv_event_get_user_data(e);
  if (to >= 0 && to < zone_pages()) { z_page = to; draw(); }
}
static void pick_zone(int city) {
  st.tz = city;
  if (act && act->set_tz) act->set_tz(city);
  draw();
}
static void on_zone(lv_event_t *e) { pick_zone(z_page * ZONES_A_PAGE + (int)(intptr_t)lv_event_get_user_data(e)); }
static void on_zone_none(lv_event_t *e) { (void)e; pick_zone(-1); }
static void keys_show(void);
// The chooser closes the same way whichever of the two it was opened as.
static void on_wifi(lv_event_t *e) {
  bool show = (intptr_t)lv_event_get_user_data(e) != 0;
  if (!show && w_what == PICK_PRN) ui_show_printers(false); else ui_show_wifi(show);
}
static void on_printers(lv_event_t *e) { (void)e; ui_show_info(false); ui_show_printers(true); }
// Forgetting the printer throws its access code away, so it takes two taps (like a new password).
static void on_forget(lv_event_t *e) {
  (void)e;
  if (!asking_forget) { ui_info_ask_forget(true); return; }
  if (act && act->printer_forget) act->printer_forget();
  ui_info_ask_forget(false);
}
static void search_again(void) {
  if (w_what == PICK_PRN) { if (act && act->printer_search) act->printer_search(); }
  else if (act && act->wifi_scan) act->wifi_scan();
}
static void wifi_join_now(void) {
  w_view = W_WAIT; w_sent = true;
  if (w_what == PICK_PRN) { if (act && act->printer_add) act->printer_add(p_serial, w_pw); }
  else if (act && act->wifi_join) act->wifi_join(w_ssid, w_pw);
  draw();
}
static void on_wifi_scan(lv_event_t *e) { (void)e; search_again(); }
static void on_wifi_row(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  w_pw[0] = 0; kb_mode = 0;
  if (w_what == PICK_PRN) {
    if (i >= st.prn_n) return;
    memcpy(p_serial, st.prn_list[i].serial, sizeof p_serial);
    memcpy(p_name, st.prn_list[i].name[0] ? st.prn_list[i].name : st.prn_list[i].model, sizeof p_name);
    // Another printer than the saved one: asked first. The same one again only gets a new access code.
    w_view = st.printer_set && !st.prn_list[i].saved ? W_ASK : W_PASS;
    keys_show();
    draw();
    return;
  }
  if (i >= st.wifi_n) return;
  memcpy(w_ssid, st.wifi_list[i].ssid, sizeof w_ssid);
  keys_show();
  if (st.wifi_list[i].secured) { w_view = W_PASS; draw(); } else wifi_join_now();
}
static void on_wifi_back(lv_event_t *e) { (void)e; w_view = (w_view == W_WAIT && w_pw[0]) ? W_PASS : W_LIST; w_sent = false; draw(); }
static void on_wifi_join(lv_event_t *e) { (void)e; if (strlen(w_pw) >= 8) wifi_join_now(); }
static void on_wifi_done(lv_event_t *e) {            // the result's button: close after a success, back to the password after a failure
  if (w_view == W_ASK) { w_view = W_PASS; draw(); return; }           // "replace": on to the access code
  if (w_what == PICK_PRN) {
    if (!w_sent && st.prn_add == UI_ADD_OK) ui_show_printers(false);
    else if (!w_sent && st.prn_add == UI_ADD_FAILED && st.prn_why != UI_ADD_WHY_CODE) { w_view = W_LIST; w_pw[0] = 0; search_again(); draw(); }
    else on_wifi_back(e);
    return;
  }
  if (!w_sent && st.wifi_join == UI_JOIN_OK) ui_show_wifi(false);
  else if (!w_sent && st.wifi_join == UI_JOIN_FAILED && st.wifi_why == UI_WHY_NOT_FOUND) { w_view = W_LIST; search_again(); draw(); }
  else on_wifi_back(e);
}

// The keyboard: three pages of keys. "Del", "ABC", "abc" and "#+=" are what such keys say in both languages.
static const char *const KB_LOWER[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
  "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n", "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
  "ABC", "z", "x", "c", "v", "b", "n", "m", "Del", "\n", "#+=", " ", "-", "_", ".", "@", ""};
static const char *const KB_UPPER[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
  "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n", "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
  "abc", "Z", "X", "C", "V", "B", "N", "M", "Del", "\n", "#+=", " ", "-", "_", ".", "@", ""};
static const char *const KB_SIGNS[] = {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "\n",
  "-", "_", "=", "+", "[", "]", "{", "}", ";", ":", "\n", "'", "\"", ",", ".", "<", ">", "/", "?", "\\", "\n",
  "abc", "|", "`", "~", " ", "Del", ""};
static void keys_show(void) {
  lv_buttonmatrix_set_map(w_keys, kb_mode == 2 ? KB_SIGNS : kb_mode == 1 ? KB_UPPER : KB_LOWER);
  if (kb_mode == 2) {
    lv_buttonmatrix_set_button_width(w_keys, 29, 2); lv_buttonmatrix_set_button_width(w_keys, 33, 4); lv_buttonmatrix_set_button_width(w_keys, 34, 2);
  } else {
    lv_buttonmatrix_set_button_width(w_keys, 29, 2); lv_buttonmatrix_set_button_width(w_keys, 37, 2);
    lv_buttonmatrix_set_button_width(w_keys, 38, 2); lv_buttonmatrix_set_button_width(w_keys, 39, 5);
  }
}
static void on_key(lv_event_t *e) {
  lv_obj_t *m = lv_event_get_target(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(m);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char *k = lv_buttonmatrix_get_button_text(m, id);
  size_t n = strlen(w_pw);
  if (!k) return;
  if (!strcmp(k, "Del")) { if (n) w_pw[n - 1] = 0; }
  else if (!strcmp(k, "ABC")) { kb_mode = 1; keys_show(); }
  else if (!strcmp(k, "abc")) { kb_mode = 0; keys_show(); }
  else if (!strcmp(k, "#+=")) { kb_mode = 2; keys_show(); }
  else if (n < (w_what == PICK_PRN ? 15u : 63u) && k[0] && !k[1]) { w_pw[n] = k[0]; w_pw[n + 1] = 0; }   // a Wi-Fi password is 8 to 63 characters; an access code fits in 15
  draw();
}

// ---------------------------------------------------------------- building the screens
static void build_rail(lv_obj_t *scr) {
  static const char *const icon[UI_PAGE_COUNT] = {ICON_HOME, ICON_FAN, ICON_LAYERS, ICON_TUNE};
  rail = box(scr, 12, 12, 88, 456, R_TILE, C_TILE);
  for (int i = 0; i < UI_PAGE_COUNT; i++) {
    nav_btn[i] = button(rail, 8, 8 + i * 111, 72, 107, NESTED(R_IN), C_TILE, C_CTRL, on_nav, i);
    nav_icon[i] = text(nav_btn[i], &font_icon_28, C_TEXT2, 0, 0);
    lv_label_set_text(nav_icon[i], icon[i]);
    lv_obj_align(nav_icon[i], LV_ALIGN_TOP_MID, 0, 22);
    nav_text[i] = text(nav_btn[i], &font_kr_18, C_TEXT2, 0, 0);
    lv_obj_align(nav_text[i], LV_ALIGN_TOP_MID, 0, 58);
  }
}

static lv_obj_t *new_page(lv_obj_t *scr) { return group(scr, 112, 12, 676, 456); }

static void build_home(lv_obj_t *p) {
  h_hero = button(p, 0, 0, 372, 456, R_TILE, C_TILE, C_CTRL, on_nav, UI_PAGE_FAN);      // the whole tile leads to the fan page
  h_title = text(h_hero, &font_kr_22, C_TEXT, 24, 24);
  lv_obj_t *hc = text(h_hero, &font_icon_24, C_TEXT2, 0, 0);
  lv_label_set_text(hc, ICON_CHEVRON);
  lv_obj_align(hc, LV_ALIGN_TOP_RIGHT, -16, 26);
  h_chip = text(h_hero, &font_kr_18, C_ACC, 0, 0);
  lv_obj_set_style_bg_opa(h_chip, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(h_chip, 16, 0);
  lv_obj_set_style_pad_hor(h_chip, 14, 0);
  lv_obj_set_style_pad_ver(h_chip, 3, 0);
  h_arc = ring(h_hero, 54, 78);
  lv_obj_t *row = number_row(h_arc, &font_num_88, &font_num_28, C_TEXT2, 4, &h_num, NULL);
  lv_obj_align(row, LV_ALIGN_CENTER, 0, 4);
  lv_label_set_text(lv_obj_get_child(row, 1), "%");
  h_rpm = text(h_hero, &font_kr_22, C_TEXT, 24, 368);
  h_why = text(h_hero, &font_kr_18, C_TEXT2, 24, 402);
  lv_obj_set_width(h_why, 324);
  lv_label_set_long_mode(h_why, LV_LABEL_LONG_DOT);

  // the printer: its state, and while it prints how far it is and how long it says it still needs
  lv_obj_t *prn = box(p, 384, 0, 292, 188, R_TILE, C_TILE);
  h_dot = box(prn, 20, 28, 10, 10, 5, C_IDLE_DOT);
  h_pname = text(prn, &font_kr_18, C_TEXT2, 38, 20);
  // Wi-Fi is an icon alone, at the right end of the line: with words beside it a long printer name ran into them.
  // The name gets the rest of the line and ends in dots if it is longer still.
  h_wifi_icon = text(prn, &font_icon_24, C_TEXT2, 0, 0);
  lv_label_set_text(h_wifi_icon, ICON_WIFI);
  lv_obj_align(h_wifi_icon, LV_ALIGN_TOP_RIGHT, -20, 20);
  lv_obj_set_width(h_pname, 292 - 38 - 20 - 24 - 12);
  lv_label_set_long_mode(h_pname, LV_LABEL_LONG_DOT);
  h_pstate = text(prn, &font_kr_28, C_TEXT, 20, 58);
  h_pct = text(prn, &font_num_28, C_TEXT, 0, 0);
  h_bar = box(prn, 20, 116, 252, 12, 6, C_TRACK);
  h_bar_fill = box(h_bar, 0, 0, 12, 12, 6, C_ACC);
  h_remain = text(prn, &font_kr_18, C_TEXT2, 20, 142);
  h_pinfo = text(prn, &font_kr_18, C_TEXT2, 20, 116);
  lv_obj_set_width(h_pinfo, 252);
  lv_label_set_long_mode(h_pinfo, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(h_pinfo, 4, 0);

  h_flt = button(p, 384, 200, 292, 256, R_TILE, C_TILE, C_CTRL, on_nav, UI_PAGE_FILTER);
  h_flt_title = text(h_flt, &font_kr_18, C_TEXT2, 20, 20);
  lv_obj_t *chev = text(h_flt, &font_icon_24, C_TEXT2, 0, 0);
  lv_label_set_text(chev, ICON_CHEVRON);
  lv_obj_align(chev, LV_ALIGN_TOP_RIGHT, -16, 20);
  lv_obj_t *frow = number_row(h_flt, &font_num_56, &font_kr_18, C_TEXT2, 8, &h_flt_num, &h_flt_unit);
  lv_obj_set_pos(frow, 20, 70);
  segments(h_flt, h_flt_seg, SEGS, 20, 172, 252, 14, 4);
  h_flt_note = text(h_flt, &font_kr_18, C_TEXT2, 20, 204);
}

static void build_fan(lv_obj_t *p) {
  lv_obj_t *hero = box(p, 0, 0, 372, 456, R_TILE, C_TILE);
  f_title = text(hero, &font_kr_22, C_TEXT, 24, 24);
  f_mode = text(hero, &font_kr_18, C_TEXT2, 0, 0);
  f_arc = ring(hero, 54, 70);
  lv_obj_add_flag(f_arc, LV_OBJ_FLAG_ADV_HITTEST);              // only the ring itself takes the finger
  lv_obj_set_style_bg_color(f_arc, lv_color_hex(C_ON_ACC), LV_PART_KNOB);
  lv_obj_set_style_radius(f_arc, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_pad_all(f_arc, -5, LV_PART_KNOB);            // a 14 px dot inside the 24 px ring
  lv_obj_add_event_cb(f_arc, on_ring, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_set_style_bg_opa(f_arc, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_add_flag(f_arc, LV_OBJ_FLAG_CLICKABLE);            // it can be turned in both modes
  lv_obj_t *row = number_row(f_arc, &font_num_88, &font_num_28, C_TEXT2, 4, &f_num, NULL);
  lv_obj_align(row, LV_ALIGN_CENTER, 0, 4);
  lv_label_set_text(lv_obj_get_child(row, 1), "%");
  f_dec = button(hero, 24, 368, 156, 64, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_step, -5);
  f_dec_i = centered(f_dec, &font_icon_28, C_TEXT);
  lv_label_set_text(f_dec_i, ICON_REMOVE);
  f_inc = button(hero, 192, 368, 156, 64, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_step, 5);
  f_inc_i = centered(f_inc, &font_icon_28, C_TEXT);
  lv_label_set_text(f_inc_i, ICON_ADD);

  lv_obj_t *mode = box(p, 384, 0, 292, 104, R_TILE, C_TILE);
  f_auto = button(mode, 8, 8, 136, 88, NESTED(R_IN), C_TILE, C_CTRL, on_mode, 0);
  f_auto_t = centered(f_auto, &font_kr_22, C_TEXT2);
  f_manual = button(mode, 148, 8, 136, 88, NESTED(R_IN), C_TILE, C_CTRL, on_mode, 1);
  f_manual_t = centered(f_manual, &font_kr_22, C_TEXT2);

  lv_obj_t *pre = box(p, 384, 116, 292, 256, R_TILE, C_TILE);
  f_pre_title = text(pre, &font_kr_18, C_TEXT2, 20, 18);
  for (int i = 0; i < 5; i++) {
    int wide = i == 4;
    f_pre[i] = button(pre, 16 + (i % 2) * 134, 56 + (i / 2) * 64, wide ? 260 : 126, 56, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_preset, i);
    f_pre_t[i] = centered(f_pre[i], &font_kr_22, C_TEXT);
  }
  f_note = text(p, &font_kr_18, C_TEXT2, 392, 384);
  lv_obj_set_width(f_note, 276);
  lv_label_set_long_mode(f_note, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(f_note, 4, 0);
}

static void build_filter(lv_obj_t *p) {
  c_hero = box(p, 0, 0, 372, 456, R_TILE, C_TILE);
  c_title = text(c_hero, &font_kr_22, C_TEXT, 24, 24);
  c_arc = ring(c_hero, 54, 70);                                  // how much of the limit is left
  c_num = text(c_arc, &font_num_88, C_TEXT, 0, 0);
  c_unit = text(c_arc, &font_kr_22, C_TEXT2, 0, 0);
  c_note = text(c_hero, &font_kr_22, C_TEXT, 24, 368);
  c_sub = text(c_hero, &font_kr_18, C_TEXT2, 24, 402);

  lv_obj_t *lim = box(p, 384, 0, 292, 232, R_TILE, C_TILE);
  c_lim_title = text(lim, &font_kr_18, C_TEXT2, 20, 20);
  lv_obj_t *lrow = number_row(lim, &font_num_56, &font_kr_18, C_TEXT2, 6, &c_lim_num, &c_lim_unit);
  lv_obj_align(lrow, LV_ALIGN_TOP_MID, 0, 62);
  lv_obj_t *dec = button(lim, 20, 148, 120, 64, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_limit, -UI_LIMIT_STEP);
  lv_label_set_text(centered(dec, &font_icon_28, C_TEXT), ICON_REMOVE);
  lv_obj_t *inc = button(lim, 152, 148, 120, 64, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_limit, UI_LIMIT_STEP);
  lv_label_set_text(centered(inc, &font_icon_28, C_TEXT), ICON_ADD);

  c_done = button(p, 384, 244, 292, 212, R_TILE, C_ACC, C_ACC_HI, on_ask, 1);
  c_done_i = text(c_done, &font_icon_36, C_ON_ACC, 0, 0);
  lv_label_set_text(c_done_i, ICON_RESTART);
  lv_obj_align(c_done_i, LV_ALIGN_CENTER, 0, -24);
  c_done_t = text(c_done, &font_kr_22, C_ON_ACC, 0, 0);
  lv_obj_align(c_done_t, LV_ALIGN_CENTER, 0, 22);

  c_ask = box(p, 384, 244, 292, 212, R_TILE, C_TILE);
  c_ask_t = text(c_ask, &font_kr_18, C_TEXT, 16, 36);
  lv_obj_set_width(c_ask_t, 260);
  lv_label_set_long_mode(c_ask_t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(c_ask_t, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(c_ask_t, 4, 0);
  lv_obj_t *no = button(c_ask, 16, 132, 126, 64, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_ask, 0);
  c_cancel_t = centered(no, &font_kr_22, C_TEXT);
  lv_obj_t *yes = button(c_ask, 150, 132, 126, 64, NESTED(R_IN), C_ACC, C_ACC_HI, on_reset, 0);
  c_reset_t = centered(yes, &font_kr_22, C_ON_ACC);
  lv_obj_add_flag(c_ask, LV_OBJ_FLAG_HIDDEN);
}

// A tile of the setup page that says how something stands and opens the page or card for it. dot: NULL for none.
static lv_obj_t *status_tile(lv_obj_t *p, int x, int y, const char *icon, lv_event_cb_t cb, lv_obj_t **title, lv_obj_t **name, lv_obj_t **dot, lv_obj_t **state) {
  lv_obj_t *tile = button(p, x, y, 332, 144, R_TILE, C_TILE, C_CTRL, cb, 1);
  lv_obj_t *ic = text(tile, &font_icon_28, C_TEXT, 20, 20);
  lv_label_set_text(ic, icon);
  *title = text(tile, &font_kr_22, C_TEXT, 58, 19);
  lv_obj_t *chev = text(tile, &font_icon_24, C_TEXT2, 0, 0);
  lv_label_set_text(chev, ICON_CHEVRON);
  lv_obj_align(chev, LV_ALIGN_TOP_RIGHT, -16, 22);
  *name = text(tile, &font_kr_18, C_TEXT2, 20, 70);
  lv_obj_set_width(*name, 292);
  lv_label_set_long_mode(*name, LV_LABEL_LONG_DOT);
  if (dot) *dot = box(tile, 20, 106, 10, 10, 5, C_IDLE_DOT);
  *state = text(tile, &font_kr_18, C_TEXT, dot ? 38 : 20, 98);
  lv_obj_set_width(*state, dot ? 274 : 292);
  lv_label_set_long_mode(*state, LV_LABEL_LONG_DOT);
  return tile;
}

static void build_setup(lv_obj_t *p) {
  lv_obj_t *wifi_title;
  status_tile(p, 0, 0, ICON_WIFI, on_wifi, &wifi_title, &s_wifi_name, &s_wifi_dot, &s_wifi_state);       // joined on this screen
  lv_label_set_text(wifi_title, "Wi-Fi");
  status_tile(p, 344, 0, ICON_PRINTER, on_info, &s_prn_title, &s_prn_name, &s_prn_dot, &s_prn_state);   // found here, or set on the web page

  lv_obj_t *bri = box(p, 0, 156, 332, 144, R_TILE, C_TILE);
  s_bri_title = text(bri, &font_kr_22, C_TEXT, 20, 20);
  lv_obj_t *dim = button(bri, 20, 64, 60, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_bright, -1);
  lv_label_set_text(centered(dim, &font_icon_28, C_TEXT), ICON_REMOVE);
  segments(bri, s_bri_seg, UI_BRIGHT_MAX, 96, 86, 140, 16, 8);
  lv_obj_t *up = button(bri, 252, 64, 60, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_bright, 1);
  lv_label_set_text(centered(up, &font_icon_28, C_TEXT), ICON_ADD);

  lv_obj_t *lang = box(p, 344, 156, 332, 144, R_TILE, C_TILE);
  s_lang_title = text(lang, &font_kr_22, C_TEXT, 20, 20);
  lv_obj_t *pair = box(lang, 20, 64, 292, 60, NESTED(R_IN), C_GROUND);
  lang_pair(pair);
  s_ko = button(pair, 4, 4, 140, 52, NESTED(R_IN), C_GROUND, C_CTRL, on_lang, 0);
  s_ko_t = centered(s_ko, &font_kr_22, C_TEXT2);
  s_en = button(pair, 148, 4, 140, 52, NESTED(R_IN), C_GROUND, C_CTRL, on_lang, 1);
  s_en_t = centered(s_en, &font_kr_22, C_TEXT2);

  status_tile(p, 0, 312, ICON_REST, on_rest, &s_rest_title, &s_rest_name, NULL, &s_rest_state);
  status_tile(p, 344, 312, ICON_SCHEDULE, on_zones, &s_clk_title, &s_clk_name, NULL, &s_clk_state);
}

// When the screen rests and what it shows then.
static void build_rest(void) {
  rest = box(lv_layer_top(), 0, 0, 800, 480, 0, C_GROUND);
  lv_obj_add_flag(rest, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *card = box(rest, 60, 20, 680, 440, R_TILE, C_TILE);
  r_title = text(card, &font_kr_22, C_TEXT, 32, 28);
  r_when = text(card, &font_kr_18, C_TEXT2, 32, 78);
  lv_obj_t *well = box(card, 32, 110, 616, 60, NESTED(R_IN), C_GROUND);
  for (int i = 0; i < UI_SLEEP_N; i++) {
    r_after[i] = button(well, 4 + i * 122, 4, 120, 52, NESTED(R_IN), C_GROUND, C_CTRL, on_sleep, i);
    r_after_t[i] = centered(r_after[i], &font_kr_18, C_TEXT2);
  }
  r_how = text(card, &font_kr_18, C_TEXT2, 32, 192);
  lv_obj_t *modes = box(card, 32, 224, 616, 60, NESTED(R_IN), C_GROUND);
  for (int i = 0; i < UI_REST_COUNT; i++) {
    r_mode[i] = button(modes, 4 + i * 203, 4, 202, 52, NESTED(R_IN), C_GROUND, C_CTRL, on_rest_mode, i);
    r_mode_t[i] = centered(r_mode[i], &font_kr_18, C_TEXT2);
  }
  r_note = text(card, &font_kr_18, C_TEXT2, 32, 300);
  lv_obj_set_width(r_note, 616);
  lv_label_set_long_mode(r_note, LV_LABEL_LONG_DOT);
  r_show = button(card, 32, 352, 300, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_rest_show, 0);
  r_show_t = centered(r_show, &font_kr_22, C_TEXT);
  lv_obj_t *shut = button(card, 488, 352, 160, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_rest, 0);
  r_close_t = centered(shut, &font_kr_22, C_TEXT);
  lv_obj_add_flag(rest, LV_OBJ_FLAG_HIDDEN);
}

// The places the clock can follow, west to east, ten to a page, each with the time it is there now: the right one can
// be told by the clock on the wall.
static void build_zones(void) {
  zones = box(lv_layer_top(), 0, 0, 800, 480, 0, C_GROUND);
  lv_obj_add_flag(zones, LV_OBJ_FLAG_CLICKABLE);
  z_title = text(zones, &font_kr_22, C_TEXT, 32, 16);
  z_status = text(zones, &font_kr_18, C_TEXT2, 32, 48);
  z_none = button(zones, 484, 16, 148, 56, R_CTRL, C_CTRL, C_CTRL_HI, on_zone_none, 0);
  z_none_t = centered(z_none, &font_kr_18, C_TEXT);
  lv_obj_t *shut = button(zones, 644, 16, 140, 56, R_CTRL, C_CTRL, C_CTRL_HI, on_zones, 0);
  z_close_t = centered(shut, &font_kr_22, C_TEXT);
  lv_obj_t *card = box(zones, 16, 84, 768, 306, R_TILE, C_TILE);
  for (int i = 0; i < ZONES_A_PAGE; i++) {               // down the left column, then down the right one
    z_row[i] = button(card, 8 + i / ZONE_ROWS * 380, 8 + i % ZONE_ROWS * 58, 372, 56, NESTED(R_IN), C_TILE, C_CTRL, on_zone, i);
    z_name[i] = text(z_row[i], &font_kr_18, C_TEXT, 0, 0);
    lv_obj_align(z_name[i], LV_ALIGN_LEFT_MID, 20, 0);
    z_time[i] = text(z_row[i], &font_kr_18, C_TEXT2, 0, 0);
  }
  z_prev = button(zones, 16, 404, 180, 60, R_CTRL, C_CTRL, C_CTRL_HI, on_zone_page, -1);
  z_prev_t = centered(z_prev, &font_kr_22, C_TEXT);
  z_pages = text(zones, &font_kr_18, C_TEXT2, 0, 0);
  z_next = button(zones, 604, 404, 180, 60, R_CTRL, C_CTRL, C_CTRL_HI, on_zone_page, 1);
  z_next_t = centered(z_next, &font_kr_22, C_TEXT);
  lv_obj_add_flag(zones, LV_OBJ_FLAG_HIDDEN);
}

static void build_info(void) {
  info = box(lv_layer_top(), 0, 0, 800, 480, 0, C_GROUND);       // covers the screen: no see-through layer to blend
  lv_obj_add_flag(info, LV_OBJ_FLAG_CLICKABLE);                  // swallows taps on what is underneath
  lv_obj_t *card = box(info, 100, 20, 600, 440, R_TILE, C_TILE);
  i_title = text(card, &font_kr_22, C_TEXT, 32, 30);
  i_now = text(card, &font_kr_18, C_TEXT, 32, 68);                // which printer is saved, or that none is
  lv_obj_set_width(i_now, 536);
  lv_label_set_long_mode(i_now, LV_LABEL_LONG_DOT);
  i_body = text(card, &font_kr_18, C_TEXT2, 32, 104);
  lv_obj_set_width(i_body, 536);
  lv_label_set_long_mode(i_body, LV_LABEL_LONG_WRAP);
  i_url = text(card, &font_kr_28, C_ACC, 32, 168);
  i_pass = text(card, &font_kr_18, C_TEXT2, 32, 212);
  i_web = text(card, &font_kr_18, C_TEXT, 32, 240);
  // What the tile is for comes first: find a printer (or another one), forget the saved one.
  lv_obj_t *find = button(card, 32, 280, 300, 60, NESTED(R_IN), C_ACC, C_ACC_HI, on_printers, 0);
  i_find_t = centered(find, &font_kr_18, C_ON_ACC);
  i_forget = button(card, 344, 280, 224, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_forget, 0);
  i_forget_t = centered(i_forget, &font_kr_18, C_TEXT);
  i_new = button(card, 32, 352, 300, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_new_pw, 0);
  i_new_t = centered(i_new, &font_kr_18, C_TEXT);
  lv_obj_t *close = button(card, 408, 352, 160, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_info, 0);
  i_close_t = centered(close, &font_kr_22, C_TEXT);
  lv_obj_add_flag(info, LV_OBJ_FLAG_HIDDEN);
}

static void build_first_setup(lv_obj_t *scr) {
  first_setup = box(scr, 0, 0, 800, 480, 0, C_GROUND);
  lv_obj_t *card = box(first_setup, 12, 12, 776, 456, R_TILE, C_TILE);
  fs_title = text(card, &font_kr_28, C_TEXT, 40, 36);
  // Both languages by name, each in its own, so the buttons can be found whichever one is showing.
  lv_obj_t *pair = box(card, 444, 24, 292, 60, NESTED(R_IN), C_GROUND);
  lang_pair(pair);
  fs_ko = button(pair, 4, 4, 140, 52, NESTED(R_IN), C_GROUND, C_CTRL, on_lang, 0);
  fs_ko_t = centered(fs_ko, &font_kr_22, C_TEXT2);
  fs_en = button(pair, 148, 4, 140, 52, NESTED(R_IN), C_GROUND, C_CTRL, on_lang, 1);
  fs_en_t = centered(fs_en, &font_kr_22, C_TEXT2);
  fs_1 = text(card, &font_kr_18, C_TEXT2, 40, 104);
  fs_ap = text(card, &font_kr_28, C_ACC, 40, 136);
  fs_pw = text(card, &font_kr_18, C_TEXT, 360, 146);
  fs_2 = text(card, &font_kr_18, C_TEXT2, 40, 204);
  fs_url = text(card, &font_kr_28, C_ACC, 40, 236);
  lv_label_set_text(fs_url, "http://192.168.4.1");
  fs_3 = text(card, &font_kr_18, C_TEXT2, 40, 304);
  lv_obj_set_width(fs_3, 696);
  lv_label_set_long_mode(fs_3, LV_LABEL_LONG_WRAP);
  // or the first of the three steps on the screen itself; the printer still needs the web page
  lv_obj_t *here = button(card, 40, 364, 340, 64, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_wifi, 1);
  fs_here_t = centered(here, &font_kr_22, C_TEXT);
  lv_obj_add_flag(first_setup, LV_OBJ_FLAG_HIDDEN);
}

// The resting screen, to be read from across the room. The icon is part of what it says: the drawer is as full as there
// is carbon left, and air rises from the neck while the fan turns. Only the three strokes of air move all the time,
// a patch of 76 x 78 pixels; once a minute everything shifts a little, so that no edge stays on the same pixels for
// hours. The backlight is turned down by display.cpp.
#define SV_DRAWER_H 98
static void air_step(lv_timer_t *t) {
  static uint32_t phase;                                  // in 1/3000 of a rise
  (void)t;
  phase = (phase + 40 + st.fan_pct * 6 / 10) % 3000;      // 4.5 s for a rise at a crawl, 1.8 s at full speed
  for (int i = 0; i < 3; i++) {
    int p = (int)((phase + (uint32_t)(i * 1000)) % 3000);
    lv_obj_set_y(sv_air[i], 48 - p * 48 / 3000);
    int o = p < 900 ? p * 255 / 900 : p > 1800 ? (3000 - p) * 255 / 1200 : 255;
    lv_obj_set_style_bg_opa(sv_air[i], (lv_opa_t)o, 0);
  }
}
static void move_step(lv_timer_t *t) {
  static const int8_t AT[8][2] = {{0, 0}, {10, 6}, {16, -4}, {6, -12}, {-6, -8}, {-14, 2}, {-10, 10}, {2, 12}};
  static int at;
  (void)t;
  at = (at + 1) % 8;
  lv_obj_set_pos(sv_move, AT[at][0], AT[at][1]);
}
static void build_saver(void) {
  saver = box(lv_layer_top(), 0, 0, 800, 480, 0, C_GROUND);
  lv_obj_add_flag(saver, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(saver, on_saver, LV_EVENT_CLICKED, NULL);
  sv_move = group(saver, 0, 0, 800, 480);
  lv_obj_t *air = group(sv_move, 119, 36, 76, 78);
  for (int i = 0; i < 3; i++) sv_air[i] = box(air, i * 33, 48, 10, i == 1 ? 30 : 22, 5, C_ACC);
  lv_obj_t *mark = lv_image_create(sv_move);
  lv_image_set_src(mark, &ui_mark);
  lv_obj_set_pos(mark, 74, 122);
  lv_obj_set_style_image_recolor(mark, lv_color_hex(C_TEXT), 0);
  lv_obj_set_style_image_recolor_opa(mark, LV_OPA_COVER, 0);
  // The drawer has round corners below and square ones above: a taller box whose top is cut off by its frame. The fill is
  // the same box in a frame that starts lower down.
  lv_obj_t *drawer = group(sv_move, 79, 247, 156, SV_DRAWER_H);
  sv_track = box(drawer, 0, -20, 156, SV_DRAWER_H + 20, 11, C_ACC_TRK);
  sv_clip = group(drawer, 0, 0, 156, SV_DRAWER_H);
  sv_fill = box(sv_clip, 0, -20, 156, SV_DRAWER_H + 20, 11, C_ACC);
  box(drawer, 40, 28, 76, 18, 9, C_GROUND);
  lv_obj_t *name = text(sv_move, &font_name_28, C_ACC, 384, 86);
  lv_label_set_text(name, "FumeTower");
  sv_row = number_row(sv_move, &font_num_104, &font_kr_28, C_TEXT2, 12, &sv_num, &sv_unit);
  lv_obj_set_pos(sv_row, 380, 134);
  sv_word = text(sv_move, &font_kr_60, C_TEXT, 384, 148);
  sv_l1 = text(sv_move, &font_kr_28, C_TEXT, 384, 274);
  sv_l2 = text(sv_move, &font_kr_22, C_TEXT2, 384, 326);
  sv_l3 = text(sv_move, &font_kr_22, C_TEXT2, 384, 362);
  lv_obj_t *line[3] = {sv_l1, sv_l2, sv_l3};
  for (int i = 0; i < 3; i++) { lv_obj_set_width(line[i], 396); lv_label_set_long_mode(line[i], LV_LABEL_LONG_DOT); }
  sv_air_timer = lv_timer_create(air_step, 60, NULL);
  sv_move_timer = lv_timer_create(move_step, 60000, NULL);
  lv_timer_pause(sv_air_timer);
  lv_timer_pause(sv_move_timer);
  lv_obj_add_flag(saver, LV_OBJ_FLAG_HIDDEN);
}

// Joining a Wi-Fi network on the screen: a list of what is in range, a keyboard for the password, the result.
static void build_wifi(void) {
  wifi = box(lv_layer_top(), 0, 0, 800, 480, 0, C_GROUND);
  lv_obj_add_flag(wifi, LV_OBJ_FLAG_CLICKABLE);

  w_list = group(wifi, 0, 0, 800, 480);
  w_title = text(w_list, &font_kr_22, C_TEXT, 32, 30);
  w_status = text(w_list, &font_kr_18, C_TEXT2, 0, 0);
  lv_obj_t *again = button(w_list, 484, 16, 148, 56, R_CTRL, C_CTRL, C_CTRL_HI, on_wifi_scan, 0);
  w_rescan_t = centered(again, &font_kr_18, C_TEXT);
  lv_obj_t *shut = button(w_list, 644, 16, 140, 56, R_CTRL, C_CTRL, C_CTRL_HI, on_wifi, 0);
  w_close_t = centered(shut, &font_kr_22, C_TEXT);
  lv_obj_t *card = box(w_list, 16, 84, 768, 380, R_TILE, C_TILE);
  for (int i = 0; i < UI_WIFI_MAX; i++) {
    w_row[i] = button(card, 8, 8 + i * 61, 752, 58, NESTED(R_IN), C_TILE, C_CTRL, on_wifi_row, i);
    w_row_name[i] = text(w_row[i], &font_kr_18, C_TEXT, 20, 0);          // the 18 px font: a name can hold any Hangul
    lv_obj_set_width(w_row_name[i], 440);
    lv_label_set_long_mode(w_row_name[i], LV_LABEL_LONG_DOT);
    lv_obj_align(w_row_name[i], LV_ALIGN_LEFT_MID, 20, 0);
    w_row_note[i] = text(w_row[i], &font_kr_18, C_TEXT2, 0, 0);
    for (int b = 0; b < 3; b++) w_row_bar[i][b] = box(w_row[i], 700 + b * 10, 34 - b * 7, 6, 10 + b * 7, 3, C_TRACK);
  }

  w_pass = group(wifi, 0, 0, 800, 480);
  lv_obj_t *back = button(w_pass, 16, 16, 120, 56, R_CTRL, C_CTRL, C_CTRL_HI, on_wifi_back, 0);
  w_back_t = centered(back, &font_kr_22, C_TEXT);
  w_name = text(w_pass, &font_kr_18, C_TEXT, 156, 20);
  lv_obj_set_width(w_name, 440);
  lv_label_set_long_mode(w_name, LV_LABEL_LONG_DOT);
  w_sub = text(w_pass, &font_kr_18, C_TEXT2, 156, 46);
  w_join = button(w_pass, 628, 16, 156, 56, R_CTRL, C_ACC, C_ACC_HI, on_wifi_join, 0);
  w_join_t = centered(w_join, &font_kr_22, C_ON_ACC);
  lv_obj_t *well = box(w_pass, 16, 84, 768, 60, R_CTRL, C_TILE);
  w_field = text(well, &font_kr_22, C_TEXT, 0, 0);                      // shown as typed: a hidden one is hard to get right on a touch screen
  lv_obj_set_width(w_field, 728);
  lv_label_set_long_mode(w_field, LV_LABEL_LONG_DOT);
  lv_obj_align(w_field, LV_ALIGN_LEFT_MID, 20, 0);
  w_keys = lv_buttonmatrix_create(w_pass);
  lv_obj_remove_style_all(w_keys);
  lv_obj_set_pos(w_keys, 10, 152);
  lv_obj_set_size(w_keys, 780, 320);
  lv_obj_set_style_pad_all(w_keys, 6, 0);
  lv_obj_set_style_pad_gap(w_keys, 6, 0);
  lv_obj_set_style_bg_opa(w_keys, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(w_keys, lv_color_hex(C_CTRL), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(w_keys, lv_color_hex(C_ACC), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_text_color(w_keys, lv_color_hex(C_ON_ACC), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_radius(w_keys, 12, LV_PART_ITEMS);
  lv_obj_set_style_text_font(w_keys, &font_kr_22, LV_PART_ITEMS);
  lv_obj_set_style_text_color(w_keys, lv_color_hex(C_TEXT), LV_PART_ITEMS);
  lv_obj_add_event_cb(w_keys, on_key, LV_EVENT_VALUE_CHANGED, NULL);
  keys_show();

  w_wait = group(wifi, 0, 0, 800, 480);
  lv_obj_t *wc = box(w_wait, 100, 90, 600, 300, R_TILE, C_TILE);
  w_wait_name = text(wc, &font_kr_18, C_TEXT2, 32, 36);
  lv_obj_set_width(w_wait_name, 536);
  lv_label_set_long_mode(w_wait_name, LV_LABEL_LONG_DOT);
  w_msg = text(wc, &font_kr_22, C_TEXT, 32, 76);
  lv_obj_set_width(w_msg, 536);
  lv_label_set_long_mode(w_msg, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(w_msg, 6, 0);
  w_wait_btn = button(wc, 380, 212, 188, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_wifi_done, 0);
  w_wait_btn_t = centered(w_wait_btn, &font_kr_22, C_TEXT);
  w_wait_no = button(wc, 180, 212, 188, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_wifi_back, 0);     // "cancel", only beside a question
  w_wait_no_t = centered(w_wait_no, &font_kr_22, C_TEXT);
  lv_obj_add_flag(wifi, LV_OBJ_FLAG_HIDDEN);
}


// New firmware: the question, how far the download is, how it ended.
static void build_update(void) {
  upd = box(lv_layer_top(), 0, 0, 800, 480, 0, C_GROUND);
  lv_obj_add_flag(upd, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *card = box(upd, 100, 90, 600, 300, R_TILE, C_TILE);
  u_name = text(card, &font_kr_18, C_TEXT2, 32, 36);
  lv_obj_set_width(u_name, 536);
  lv_label_set_long_mode(u_name, LV_LABEL_LONG_DOT);
  u_msg = text(card, &font_kr_22, C_TEXT, 32, 76);
  lv_obj_set_width(u_msg, 536);
  lv_label_set_long_mode(u_msg, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(u_msg, 6, 0);
  u_pct = text(card, &font_num_28, C_TEXT, 0, 0);
  u_bar = box(card, 32, 220, 536, 12, 6, C_TRACK);
  u_fill = box(u_bar, 0, 0, 12, 12, 6, C_ACC);
  u_no = button(card, 180, 212, 188, 60, NESTED(R_IN), C_CTRL, C_CTRL_HI, on_update, 0);
  u_no_t = centered(u_no, &font_kr_22, C_TEXT);
  u_yes = button(card, 380, 212, 188, 60, NESTED(R_IN), C_ACC, C_ACC_HI, on_update, 1);
  u_yes_t = centered(u_yes, &font_kr_22, C_ON_ACC);
  lv_obj_add_flag(upd, LV_OBJ_FLAG_HIDDEN);
}

// ---------------------------------------------------------------- drawing the state
static void fill(lv_obj_t **seg, int n, int lit, uint32_t on, uint32_t off) {
  for (int i = 0; i < n; i++) set_bg(seg[i], i < lit ? on : off);
}

static void draw_nav(void) {
  static const int name[UI_PAGE_COUNT] = {S_NAV_HOME, S_NAV_FAN, S_NAV_FILTER, S_NAV_SETUP};
  for (int i = 0; i < UI_PAGE_COUNT; i++) {
    bool on = i == cur_page;
    set_bg(nav_btn[i], on ? C_ACC : C_TILE);
    set_bg_pressed(nav_btn[i], on ? C_ACC_HI : C_CTRL);
    set_color(nav_icon[i], on ? C_ON_ACC : C_TEXT2);
    set_color(nav_text[i], on ? C_ON_ACC : C_TEXT2);
    label(nav_text[i], T(name[i]));
    align(nav_text[i], LV_ALIGN_TOP_MID, 0, 58);
    show_if(page[i], on);
  }
}

// ---- the clock
int ui_local_minute(const ui_state_t *s) {
  if (s->tz < 0 || s->tz >= TZ_CITY_N || !s->utc_min) return -1;
  return tz_minute_of_day(TZ_CITIES[s->tz].posix, (int64_t)s->utc_min * 60);
}
static void time_text(char *b, size_t n, int minute) {                 // "오후 1:05", "1:05 PM"
  int h = minute / 60 % 24, h12 = h % 12 ? h % 12 : 12;
  const char *half = T(h < 12 ? S_AM : S_PM);
  if (st.lang == 1) snprintf(b, n, "%d:%02d %s", h12, minute % 60, half);
  else snprintf(b, n, "%s %d:%02d", half, h12, minute % 60);
}

// What the resting screen says: one thing large, by what matters most at the moment.
static void draw_saver(bool stalled, bool due, int left, int limit, int hours) {
  int now = ui_local_minute(&st);
  char when[32];
  bool prog = st.printing && st.progress_pct >= 0;
  bool purge = !st.printing && st.purge_left_min > 0;
  uint32_t big = C_TEXT;
  const char *num = NULL, *unit = "", *word = "";
  char nb[16];
  uint32_t l2 = C_TEXT2, l3 = C_TEXT2;
  bool third = false, before = false;
  // the line about the carbon
  char carbon[64];
  if (due) snprintf(carbon, sizeof carbon, "%s", T(S_DUE)); else lv_snprintf(carbon, sizeof carbon, T(S_SV_CARBON_FMT), left);
  uint32_t cc = due ? C_AMBER : C_TEXT2;

  if (stalled) {
    word = T(S_SV_BIG_STALLED); big = C_AMBER;
    label(sv_l1, T(S_SV_CHECK_FAN)); label(sv_l2, carbon); l2 = cc;
  } else if (st.printing && st.paused) {
    word = T(S_SV_BIG_PAUSED); big = C_AMBER;
    label(sv_l1, T(S_SV_CHECK));
    if (prog) labelf(sv_l2, T(S_SV_PAUSED_AT_FMT), LV_MIN(st.progress_pct, 100)); else label(sv_l2, "");
    label(sv_l3, carbon); l3 = cc; third = true;
  } else if (st.printing) {
    if (prog) { snprintf(nb, sizeof nb, "%d", LV_MIN(st.progress_pct, 100)); num = nb; unit = "%"; } else word = T(S_SV_BIG_PRINTING);
    if (st.remaining_min >= 60) labelf(sv_l1, T(S_SV_PRINT_HM_FMT), st.remaining_min / 60, st.remaining_min % 60);
    else if (st.remaining_min >= 0) labelf(sv_l1, T(S_SV_PRINT_M_FMT), st.remaining_min);
    else label(sv_l1, prog ? T(S_PRINTING) : "");
    if (now >= 0 && st.remaining_min > 0) {
      time_text(when, sizeof when, (now + st.remaining_min) % 1440);
      labelf(sv_l2, T(S_SV_END_FMT), when);
      label(sv_l3, carbon); l3 = cc; third = true;
    } else { label(sv_l2, carbon); l2 = cc; }
  } else if (purge) {
    word = T(st.print_failed ? S_SV_BIG_FAILED : S_SV_BIG_DONE);
    labelf(sv_l1, T(S_SV_PURGE_FMT), st.purge_left_min);
    label(sv_l2, carbon); l2 = cc;
  } else if (due) {
    word = T(S_SV_BIG_DUE); big = C_AMBER;
    labelf(sv_l1, T(S_SV_RAN_FMT), hours);
    labelf(sv_l2, T(S_SV_LIMIT_FMT), limit);
  } else {
    const char *state = T(!st.wifi_connected ? S_NO_WIFI : !st.printer_set ? S_PRINTER_NONE : !st.printer_online ? S_SV_OFFLINE : S_SV_IDLE);
    if (now >= 0) {                                    // nothing going on: a clock
      int h = now / 60;
      snprintf(nb, sizeof nb, "%d:%02d", h % 12 ? h % 12 : 12, now % 60);
      num = nb; unit = T(h < 12 ? S_AM : S_PM);
      label(sv_l1, carbon);
      before = st.lang != 1;                           // "오후 1:05" but "1:05 PM"
    } else {
      snprintf(nb, sizeof nb, "%d", left);
      num = nb; unit = T(S_HOURS);
      label(sv_l1, T(S_SV_UNTIL));
    }
    label(sv_l2, state);
    if (st.printer_set && (!st.printer_online || !st.wifi_connected)) l2 = C_AMBER;
  }
  if (num) { label(sv_num, num); label(sv_unit, unit); if ((lv_obj_get_index(sv_unit) == 0) != before) lv_obj_move_to_index(sv_unit, before ? 0 : 1); } else { label(sv_word, word); set_color(sv_word, big); }
  show_if(sv_row, num != NULL); show_if(sv_word, num == NULL);
  if (!third) label(sv_l3, "");
  set_color(sv_l2, l2); set_color(sv_l3, l3);
  // the icon
  int full = due ? SV_DRAWER_H : LV_MAX(6, SV_DRAWER_H * left / limit), off = SV_DRAWER_H - LV_MIN(full, SV_DRAWER_H);
  static int off_was = -1;
  if (off != off_was) {
    off_was = off;
    lv_obj_set_pos(sv_clip, 0, off); lv_obj_set_height(sv_clip, SV_DRAWER_H - off); lv_obj_set_y(sv_fill, -20 - off);
  }
  set_bg(sv_fill, due ? C_AMBER : C_ACC);
  bool blowing = st.fan_pct > 0 && !stalled;
  for (int i = 0; i < 3; i++) show_if(sv_air[i], blowing);
  if (saver_on && blowing) lv_timer_resume(sv_air_timer); else lv_timer_pause(sv_air_timer);
}

static void draw(void) {
  char buf[128];
  int hours = (int)(st.run_minutes / 60);
  int limit = st.limit_hours < 1 ? 1 : st.limit_hours;
  bool due = hours >= limit;
  int left = LV_MAX(0, limit - hours);
  int lit = due ? SEGS : (left * SEGS + limit / 2) / limit;                  // what is left; all of it, in amber, when it is due
  if (!due && lit < 1) lit = 1;
  bool moving = st.fan_pct > 0;
  bool auto_run = moving && !st.manual;
  bool stalled = st.fan_stalled;          // a fault: it takes the tile's colour and its last line whatever else is going on

  show_if(first_setup, st.setup_mode);
  label(fs_title, T(S_SETUP_TITLE));
  label(fs_1, T(S_SETUP_STEP1));
  label(fs_ap, st.ap_name);
  labelf(fs_pw, T(S_SETUP_PASS_FMT), st.ap_pass);
  label(fs_2, T(S_SETUP_STEP2));
  label(fs_3, T(S_SETUP_STEP3));
  label(fs_ko_t, T(S_LANG_KO));
  label(fs_en_t, T(S_LANG_EN));
  label(fs_here_t, T(S_WIFI_HERE));
  set_bg(fs_ko, st.lang == 0 ? C_ACC : C_GROUND);
  set_color(fs_ko_t, st.lang == 0 ? C_ON_ACC : C_TEXT2);
  set_bg(fs_en, st.lang == 1 ? C_ACC : C_GROUND);
  set_color(fs_en_t, st.lang == 1 ? C_ON_ACC : C_TEXT2);
  draw_nav();

  // ---- home
  set_bg(h_hero, stalled ? C_AMBER_BG : moving ? C_ACC_BG : C_TILE);
  arc_color(h_arc, LV_PART_MAIN, stalled ? C_AMBER_TRK : moving ? C_ACC_TRK : C_TRACK);
  arc_color(h_arc, LV_PART_INDICATOR, stalled ? C_AMBER : C_ACC);
  arc_ind_opa(h_arc, moving ? LV_OPA_COVER : LV_OPA_TRANSP);
  lv_arc_set_value(h_arc, st.fan_pct);
  label(h_title, T(S_FAN_SPEED));
  label(h_chip, T(st.manual ? S_MANUAL : S_AUTO));
  set_color(h_chip, stalled ? C_AMBER : moving ? C_ACC : C_TEXT2);
  set_bg(h_chip, stalled ? C_AMBER_TRK : moving ? C_ACC_TRK : C_CTRL);
  align(h_chip, LV_ALIGN_TOP_RIGHT, -48, 24);
  labelf(h_num, "%d", st.fan_pct);
  if (st.fan_rpm >= 0) {
    if (st.fan_rpm >= 1000) labelf(h_rpm, "%d,%03d rpm", st.fan_rpm / 1000, st.fan_rpm % 1000);
    else labelf(h_rpm, "%d rpm", st.fan_rpm);
    lv_obj_remove_flag(h_rpm, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(h_rpm, LV_OBJ_FLAG_HIDDEN);
  }
  set_color(h_rpm, stalled ? C_AMBER : C_TEXT);
  set_color(h_why, stalled ? C_AMBER : C_TEXT2);
  if (stalled) snprintf(buf, sizeof buf, "%s", T(S_WHY_STALLED));
  else if (st.manual) snprintf(buf, sizeof buf, "%s", T(S_WHY_MANUAL));
  else if (!st.printer_set) snprintf(buf, sizeof buf, "%s", T(S_WHY_NONE));
  else if (!st.wifi_connected) snprintf(buf, sizeof buf, "%s", T(S_WHY_NO_WIFI));
  else if (!st.printer_online) snprintf(buf, sizeof buf, "%s", T(S_WHY_OFFLINE));
  else if (st.printing && st.exhaust_pct > 0) snprintf(buf, sizeof buf, T(S_WHY_TRACK), st.exhaust_pct);
  else if (st.printing) snprintf(buf, sizeof buf, "%s", T(S_WHY_PRINTING));
  else if (auto_run) snprintf(buf, sizeof buf, "%s", T(S_WHY_RUNON));
  else snprintf(buf, sizeof buf, "%s", T(S_WHY_IDLE));
  label(h_why, buf);

  set_bg(h_dot, st.printing ? C_ACC : C_IDLE_DOT);
  label(h_pname, st.printer_set && st.printer_name[0] ? st.printer_name : "—");
  label(h_wifi_icon, st.wifi_connected ? ICON_WIFI : ICON_WIFI_OFF);
  set_color(h_wifi_icon, st.wifi_connected ? C_TEXT2 : C_RED);
  // without Wi-Fi the card says so in words: the icon alone is easy to miss, and "connecting to the printer" would mislead
  int pstate = !st.printer_set ? S_PRINTER_NONE : !st.wifi_connected ? S_NO_WIFI : !st.printer_online ? S_PRINTER_OFFLINE : st.printing ? S_PRINTING : S_IDLE;
  label(h_pstate, T(pstate));
  bool prog = st.printer_online && st.printing && st.progress_pct >= 0;
  int pct = st.progress_pct > 100 ? 100 : st.progress_pct;
  show_if(h_bar, prog); show_if(h_pct, prog); show_if(h_remain, prog); show_if(h_pinfo, !prog);
  if (prog) {
    labelf(h_pct, "%d%%", pct);
    align(h_pct, LV_ALIGN_TOP_RIGHT, -20, 62);
    set_w(h_bar_fill, pct < 5 ? 12 : 252 * pct / 100);           // never narrower than its own round ends
    if (st.remaining_min >= 60) labelf(h_remain, T(S_REMAIN_HM_FMT), st.remaining_min / 60, st.remaining_min % 60);
    else if (st.remaining_min >= 0) labelf(h_remain, T(S_REMAIN_M_FMT), st.remaining_min);
    else label(h_remain, "");
  } else if (!st.printer_set) label(h_pinfo, T(S_WHY_NONE));
  else if (!st.wifi_connected) label(h_pinfo, T(S_WHY_NO_WIFI));
  else if (!st.printer_online) label(h_pinfo, T(S_WHY_OFFLINE));
  else labelf(h_pinfo, T(S_EXHAUST_FMT), st.exhaust_pct);

  set_bg(h_flt, due ? C_AMBER_BG : C_TILE);
  label(h_flt_title, T(S_FILTER));
  labelf(h_flt_num, "%d", left);
  set_color(h_flt_num, due ? C_AMBER : C_TEXT);
  label(h_flt_unit, T(S_H_LEFT));
  fill(h_flt_seg, SEGS, lit, due ? C_AMBER : C_ACC, due ? C_AMBER_TRK : C_TRACK);
  if (due) label(h_flt_note, T(S_DUE)); else labelf(h_flt_note, T(S_USED_OF_FMT), hours, limit);
  set_color(h_flt_note, due ? C_AMBER : C_TEXT2);

  // ---- fan
  int shown = st.manual ? st.manual_pct : st.fan_pct;
  label(f_title, T(S_FAN_SPEED));
  label(f_mode, T(st.manual ? S_MANUAL : S_AUTO));
  align(f_mode, LV_ALIGN_TOP_RIGHT, -24, 28);
  lv_arc_set_value(f_arc, shown);
  arc_color(f_arc, LV_PART_INDICATOR, st.manual ? C_ACC : C_ACC_DIM);
  arc_ind_opa(f_arc, LV_OPA_COVER);
  labelf(f_num, "%d", shown);
  enable(f_dec, f_dec_i, true);
  enable(f_inc, f_inc_i, true);
  label(f_auto_t, T(S_AUTO));
  label(f_manual_t, T(S_MANUAL));
  set_bg(f_auto, st.manual ? C_TILE : C_ACC);
  set_color(f_auto_t, st.manual ? C_TEXT2 : C_ON_ACC);
  set_bg(f_manual, st.manual ? C_ACC : C_TILE);
  set_color(f_manual_t, st.manual ? C_ON_ACC : C_TEXT2);
  set_bg_pressed(f_auto, st.manual ? C_CTRL : C_ACC_HI);
  set_bg_pressed(f_manual, st.manual ? C_ACC_HI : C_CTRL);
  label(f_pre_title, T(S_PRESETS));
  for (int i = 0; i < 5; i++) {
    if (i == 0) label(f_pre_t[i], T(S_OFF)); else labelf(f_pre_t[i], "%d%%", PRESET[i]);
    enable(f_pre[i], f_pre_t[i], true);
    if (st.manual && st.manual_pct == PRESET[i]) { set_bg(f_pre[i], C_ACC); set_color(f_pre_t[i], C_ON_ACC); }
  }
  label(f_note, T(st.manual ? S_NOTE_MANUAL : S_NOTE_AUTO));

  // ---- filter
  int rest_pct = due ? 100 : LV_MAX(1, left * 100 / limit);
  set_bg(c_hero, due ? C_AMBER_BG : C_TILE);
  label(c_title, T(S_CARBON_LEFT));
  lv_arc_set_value(c_arc, rest_pct);
  arc_color(c_arc, LV_PART_MAIN, due ? C_AMBER_TRK : C_TRACK);
  arc_color(c_arc, LV_PART_INDICATOR, due ? C_AMBER : C_ACC);
  labelf(c_num, "%d", left);
  set_color(c_num, due ? C_AMBER : C_TEXT);
  align(c_num, LV_ALIGN_CENTER, 0, -10);
  label(c_unit, T(S_HOURS));
  align(c_unit, LV_ALIGN_CENTER, 0, 52);
  if (due) label(c_note, T(S_DUE)); else labelf(c_note, T(S_USED_FMT), hours);
  set_color(c_note, due ? C_AMBER : C_TEXT);
  if (due) labelf(c_sub, T(S_USED_FMT), hours); else label(c_sub, T(S_CARBON_NOTE));
  label(c_lim_title, T(S_REPLACE_AFTER));
  labelf(c_lim_num, "%d", st.limit_hours);
  label(c_lim_unit, T(S_HOURS));
  label(c_done_t, T(S_REPLACED));
  // It calls for a tap only when there is something to do; until then it is a tile like the others.
  set_bg(c_done, due ? C_ACC : C_TILE); set_bg_pressed(c_done, due ? C_ACC_HI : C_CTRL);
  set_color(c_done_t, due ? C_ON_ACC : C_TEXT); set_color(c_done_i, due ? C_ON_ACC : C_TEXT2);
  labelf(c_ask_t, T(S_CONFIRM_RESET), limit);
  label(c_cancel_t, T(S_CANCEL));
  label(c_reset_t, T(S_RESET));
  show_if(c_done, !asking_reset); show_if(c_ask, asking_reset);

  // ---- setup
  label(s_wifi_name, st.wifi_ssid[0] ? st.wifi_ssid : "—");
  set_bg(s_wifi_dot, st.wifi_connected ? C_ACC : C_AMBER);
  label(s_wifi_state, T(st.wifi_connected ? S_CONNECTED : S_NOT_CONNECTED));
  label(s_prn_title, T(S_PRINTER_LINK));
  label(s_prn_name, st.printer_set && st.printer_name[0] ? st.printer_name : "—");
  set_bg(s_prn_dot, st.printer_online ? C_ACC : st.printer_set ? C_AMBER : C_IDLE_DOT);
  label(s_prn_state, T(!st.printer_set ? S_NOT_SET : st.printer_online ? S_CONNECTED : S_NOT_CONNECTED));
  label(s_bri_title, T(S_BRIGHTNESS));
  fill(s_bri_seg, UI_BRIGHT_MAX, st.brightness, C_ACC, C_TRACK);
  static const int REST_MODE[UI_REST_COUNT] = {S_REST_SAVER, S_REST_NIGHT, S_REST_OFF};
  static const int REST_NOTE[UI_REST_COUNT] = {S_REST_NOTE_SAVER, S_REST_NOTE_NIGHT, S_REST_NOTE_OFF};
  int mode = st.rest_mode >= 0 && st.rest_mode < UI_REST_COUNT ? st.rest_mode : 0;
  label(s_rest_title, T(S_REST_TITLE));
  if (st.sleep_min) labelf(s_rest_name, T(S_REST_AFTER_FMT), st.sleep_min); else label(s_rest_name, T(S_REST_NEVER));
  label(s_rest_state, st.sleep_min ? T(REST_MODE[mode]) : "");
  int here = ui_local_minute(&st);
  bool placed = st.tz >= 0 && st.tz < TZ_CITY_N;
  label(s_clk_title, T(S_CLOCK));
  label(s_clk_name, placed ? st.lang == 1 ? TZ_CITIES[st.tz].en : TZ_CITIES[st.tz].ko : T(S_CLOCK_NONE));
  if (here >= 0) { time_text(buf, sizeof buf, here); label(s_clk_state, buf); } else label(s_clk_state, placed ? T(S_CLOCK_WAIT) : "");

  // ---- the resting screen's card
  label(r_title, T(S_REST_TITLE));
  label(r_when, T(S_REST_WHEN));
  for (int i = 0; i < UI_SLEEP_N; i++) {
    bool on = st.sleep_min == UI_SLEEP_CHOICES[i];
    if (i == 0) label(r_after_t[i], T(S_SLEEP_NEVER)); else labelf(r_after_t[i], T(S_MIN_FMT), UI_SLEEP_CHOICES[i]);
    set_bg(r_after[i], on ? C_ACC : C_GROUND);
    set_bg_pressed(r_after[i], on ? C_ACC_HI : C_CTRL);
    set_color(r_after_t[i], on ? C_ON_ACC : C_TEXT2);
  }
  label(r_how, T(S_REST_HOW));
  for (int i = 0; i < UI_REST_COUNT; i++) {
    bool on = mode == i;
    label(r_mode_t[i], T(REST_MODE[i]));
    set_bg(r_mode[i], on ? C_ACC : C_GROUND);
    set_bg_pressed(r_mode[i], on ? C_ACC_HI : C_CTRL);
    set_color(r_mode_t[i], on ? C_ON_ACC : C_TEXT2);
  }
  bool no_time = mode == UI_REST_NIGHT && !placed;
  label(r_note, T(no_time ? S_REST_NEED_TIME : REST_NOTE[mode]));
  set_color(r_note, no_time ? C_AMBER : C_TEXT2);
  label(r_show_t, T(S_REST_SHOW));
  enable(r_show, r_show_t, mode != UI_REST_OFF);         // nothing to look at when it is always dark
  label(r_close_t, T(S_CLOSE));

  // ---- the time zone chooser
  label(z_title, T(S_ZONE_PICK));
  label(z_status, T(S_ZONE_NOTE));
  label(z_none_t, T(S_ZONE_NO_CLOCK));
  set_bg(z_none, placed ? C_CTRL : C_ACC); set_bg_pressed(z_none, placed ? C_CTRL_HI : C_ACC_HI); set_color(z_none_t, placed ? C_TEXT : C_ON_ACC);
  label(z_close_t, T(S_CLOSE));
  for (int i = 0; i < ZONES_A_PAGE; i++) {
    int c = z_page * ZONES_A_PAGE + i;
    show_if(z_row[i], c < TZ_CITY_N);
    if (c >= TZ_CITY_N) continue;
    bool on = c == st.tz;
    label(z_name[i], st.lang == 1 ? TZ_CITIES[c].en : TZ_CITIES[c].ko);
    if (st.utc_min) time_text(buf, sizeof buf, tz_minute_of_day(TZ_CITIES[c].posix, (int64_t)st.utc_min * 60));
    else {                                             // no time yet: how far from world time in winter
      int o = tz_offset_min(TZ_CITIES[c].posix, 1767225600), a = o < 0 ? -o : o;
      if (a % 60) snprintf(buf, sizeof buf, "UTC%c%d:%02d", o < 0 ? '-' : '+', a / 60, a % 60); else snprintf(buf, sizeof buf, "UTC%c%d", o < 0 ? '-' : '+', a / 60);
    }
    label(z_time[i], buf);
    align(z_time[i], LV_ALIGN_RIGHT_MID, -20, 0);
    set_bg(z_row[i], on ? C_ACC : C_TILE);
    set_bg_pressed(z_row[i], on ? C_ACC_HI : C_CTRL);
    set_color(z_name[i], on ? C_ON_ACC : C_TEXT);
    set_color(z_time[i], on ? C_ON_ACC : C_TEXT2);
  }
  label(z_prev_t, T(S_PREV)); label(z_next_t, T(S_NEXT));
  enable(z_prev, z_prev_t, z_page > 0); enable(z_next, z_next_t, z_page < zone_pages() - 1);
  labelf(z_pages, "%d / %d", z_page + 1, zone_pages());
  align(z_pages, LV_ALIGN_BOTTOM_MID, 0, -34);
  label(s_lang_title, T(S_LANGUAGE));
  label(s_ko_t, T(S_LANG_KO));
  label(s_en_t, T(S_LANG_EN));
  set_bg(s_ko, st.lang == 0 ? C_ACC : C_GROUND);
  set_color(s_ko_t, st.lang == 0 ? C_ON_ACC : C_TEXT2);
  set_bg(s_en, st.lang == 1 ? C_ACC : C_GROUND);
  set_color(s_en_t, st.lang == 1 ? C_ON_ACC : C_TEXT2);

  // ---- info card
  label(i_title, T(S_INFO_TITLE));
  if (st.wifi_connected && st.ip[0]) {
    label(i_body, T(S_INFO_BODY));
    labelf(i_url, "http://%s", st.ip);
    label(i_pass, T(S_INFO_NAME));
  } else if (st.ap_up) {                         // the saved Wi-Fi is out of reach: the way in is the setup network
    label(i_body, T(S_INFO_BODY_AP));
    label(i_url, "http://192.168.4.1");
    labelf(i_pass, T(S_INFO_AP_FMT), st.ap_name, st.ap_pass);
  } else {
    label(i_body, T(S_INFO_BODY));
    label(i_url, T(S_NOT_CONNECTED));
    label(i_pass, "");
  }
  if (st.web_pass[0]) labelf(i_web, T(S_INFO_WEBPW_FMT), st.web_pass);
  else label(i_web, T(S_INFO_WEBPW_OWN));
  label(i_new_t, T(asking_new_pw ? S_NEW_PW_SURE : S_NEW_PW));
  set_color(i_new_t, asking_new_pw ? C_AMBER : C_TEXT);
  if (st.printer_set) labelf(i_now, T(S_PRN_SAVED_FMT), st.printer_name); else label(i_now, T(S_NOT_SET));
  set_color(i_now, st.printer_set ? C_TEXT : C_TEXT2);
  label(i_find_t, T(st.printer_set ? S_PRN_CHANGE : S_PRN_FIND));
  show_if(i_forget, st.printer_set);
  label(i_forget_t, T(asking_forget ? S_PRN_FORGET_SURE : S_PRN_FORGET));
  set_color(i_forget_t, asking_forget ? C_AMBER : C_TEXT);
  label(i_close_t, T(S_CLOSE));

  // ---- new firmware
  if (st.upd != UI_UPD_NONE) {
    bool asks = st.upd == UI_UPD_ASK, loads = st.upd == UI_UPD_LOADING, says = st.upd == UI_UPD_FAILED || st.upd == UI_UPD_WENT_BACK;
    labelf(u_name, T(S_UPD_NAME_FMT), st.upd_version);
    label(u_msg, T(asks ? (st.upd_file ? S_UPD_ASK_FILE : S_UPD_ASK) : loads ? (st.upd_file ? S_UPD_LOADING_FILE : S_UPD_LOADING)
                 : st.upd == UI_UPD_INSTALLED ? S_UPD_INSTALLED : st.upd == UI_UPD_WENT_BACK ? S_UPD_WENT_BACK : st.upd_offline ? S_UPD_FAILED_NET : S_UPD_FAILED));
    set_color(u_msg, says ? C_AMBER : C_TEXT);
    show_if(u_bar, loads); show_if(u_pct, loads); show_if(u_yes, asks); show_if(u_no, asks || says);
    int p = LV_MIN(LV_MAX(st.upd_pct, 0), 100);
    if (loads) { labelf(u_pct, "%d%%", p); align(u_pct, LV_ALIGN_TOP_RIGHT, -32, 176); set_w(u_fill, p < 3 ? 12 : 536 * p / 100); }
    label(u_no_t, T(says ? S_CLOSE : st.upd_file ? S_CANCEL : S_UPD_LATER));
    align(u_no, LV_ALIGN_TOP_LEFT, says ? 380 : 180, 212);         // a button on its own stands at the right
    label(u_yes_t, T(st.upd_file ? S_UPD_INSTALL : S_UPD_NOW));
  }
  show_if(upd, st.upd != UI_UPD_NONE);

  draw_saver(stalled, due, left, limit, hours);

  // ---- the chooser (Wi-Fi networks or printers)
  bool prn = w_what == PICK_PRN;
  int result = prn ? st.prn_add : st.wifi_join;                        // UI_ADD_... and UI_JOIN_... count alike: idle, trying, failed, ok
  if (w_sent && result == UI_JOIN_TRYING) w_sent = false;             // from here on the firmware's answer is about this attempt
  bool trying = w_sent || result == UI_JOIN_TRYING;
  bool ask = w_view == W_ASK;
  show_if(w_list, w_view == W_LIST); show_if(w_pass, w_view == W_PASS); show_if(w_wait, w_view == W_WAIT || ask);
  label(w_title, T(prn ? S_PRN_PICK : S_WIFI_PICK));
  if (prn) label(w_status, !st.wifi_connected ? T(S_PRN_NEED_WIFI) : st.prn_n == 0 ? T(S_PRN_SEARCHING) : "");
  else label(w_status, st.wifi_scanning ? T(S_WIFI_SCANNING) : st.wifi_n == 0 ? T(S_WIFI_NONE) : "");
  lv_obj_align_to(w_status, w_title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 2);
  align(w_title, LV_ALIGN_TOP_LEFT, 32, lv_label_get_text(w_status)[0] ? 16 : 30);
  lv_obj_align_to(w_status, w_title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 2);
  label(w_rescan_t, T(S_WIFI_RESCAN));
  label(w_close_t, T(S_CLOSE));
  for (int i = 0; i < UI_WIFI_MAX; i++) {
    bool have = i < (prn ? (i < UI_PRN_MAX ? st.prn_n : 0) : st.wifi_n);
    show_if(w_row[i], have);
    if (!have) continue;
    if (prn) {
      // The name the owner gave the printer; its model beside it. The serial number is not shown: screens end up in photos.
      label(w_row_name[i], st.prn_list[i].name[0] ? st.prn_list[i].name : st.prn_list[i].model);
      if (st.prn_list[i].saved) labelf(w_row_note[i], "%s%s%s", st.prn_list[i].name[0] ? st.prn_list[i].model : "", st.prn_list[i].name[0] && st.prn_list[i].model[0] ? " · " : "", T(S_PRN_SAVED));
      else label(w_row_note[i], st.prn_list[i].name[0] ? st.prn_list[i].model : "");
      align(w_row_note[i], LV_ALIGN_RIGHT_MID, -20, 0);
      set_color(w_row_note[i], st.prn_list[i].saved ? C_ACC : C_TEXT2);
    } else {
      label(w_row_name[i], st.wifi_list[i].ssid);
      label(w_row_note[i], st.wifi_list[i].secured ? "" : T(S_WIFI_OPEN));
      align(w_row_note[i], LV_ALIGN_RIGHT_MID, -72, 0);
      set_color(w_row_note[i], C_TEXT2);
    }
    for (int b = 0; b < 3; b++) { show_if(w_row_bar[i][b], !prn); set_bg(w_row_bar[i][b], !prn && b < st.wifi_list[i].bars ? C_TEXT : C_TRACK); }
  }
  label(w_back_t, T(S_BACK));
  label(w_name, prn ? p_name : w_ssid);
  label(w_sub, T(prn ? S_PRN_CODE : S_WIFI_PASSWORD));
  label(w_join_t, T(S_WIFI_JOIN));
  bool can = strlen(w_pw) >= 8;
  set_bg(w_join, can ? C_ACC : C_CTRL_OFF);
  set_color(w_join_t, can ? C_ON_ACC : C_TEXT_OFF);
  snprintf(buf, sizeof buf, "%s|", w_pw);                             // the bar stands where the next character goes
  label(w_field, buf);
  label(w_wait_name, prn ? p_name : w_ssid);
  int msg, btn;
  if (ask) { msg = S_PRN_ASK; btn = S_PRN_REPLACE; }
  else if (prn) {
    msg = trying ? S_PRN_TRYING : result == UI_ADD_OK ? S_PRN_OK : st.prn_why == UI_ADD_WHY_CODE ? S_PRN_FAIL_CODE
          : st.prn_why == UI_ADD_WHY_NOT_PRINTER ? S_PRN_FAIL_CERT : S_PRN_FAIL_NONE;
    btn = result == UI_ADD_OK ? S_CLOSE : st.prn_why == UI_ADD_WHY_CODE ? S_WIFI_RETRY : S_WIFI_REPICK;
  } else {
    msg = trying ? S_WIFI_JOINING : result == UI_JOIN_OK ? S_WIFI_OK : st.wifi_why == UI_WHY_PASSWORD ? S_WIFI_FAIL
          : st.wifi_why == UI_WHY_NOT_FOUND ? S_WIFI_FAIL_GONE : S_WIFI_FAIL_OTHER;
    btn = result == UI_JOIN_OK ? S_CLOSE : st.wifi_why == UI_WHY_NOT_FOUND ? S_WIFI_REPICK : S_WIFI_RETRY;
  }
  label(w_msg, T(msg));
  set_color(w_msg, ask || trying || result == UI_JOIN_OK ? C_TEXT : C_AMBER);
  show_if(w_wait_btn, ask || !trying);
  label(w_wait_btn_t, T(btn));
  set_bg(w_wait_btn, ask ? C_ACC : C_CTRL);
  set_bg_pressed(w_wait_btn, ask ? C_ACC_HI : C_CTRL_HI);
  set_color(w_wait_btn_t, ask ? C_ON_ACC : C_TEXT);
  show_if(w_wait_no, ask);
  label(w_wait_no_t, T(S_CANCEL));
}

// ---------------------------------------------------------------- public
void ui_init(const ui_actions_t *actions) {
  act = actions;
  memset(&st, 0, sizeof st);
  st.limit_hours = 200;
  st.brightness = 2;
  st.fan_rpm = -1;
  st.progress_pct = st.remaining_min = -1;
  st.sleep_min = 5;
  st.tz = -1;
  lv_obj_t *scr = lv_screen_active();
  lv_obj_remove_style_all(scr);
  lv_obj_set_style_bg_color(scr, lv_color_hex(C_GROUND), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  build_rail(scr);
  for (int i = 0; i < UI_PAGE_COUNT; i++) page[i] = new_page(scr);
  build_home(page[UI_PAGE_HOME]);
  build_fan(page[UI_PAGE_FAN]);
  build_filter(page[UI_PAGE_FILTER]);
  build_setup(page[UI_PAGE_SETUP]);
  build_first_setup(scr);
  build_wifi();
  build_info();
  build_rest();
  build_zones();
  build_update();
  build_saver();                 // last: it covers everything else
  draw();
}

void ui_update(const ui_state_t *state) {
  if (have_state && memcmp(&st, state, sizeof st) == 0) return;
  st = *state;
  have_state = true;
  draw();
}

void ui_show_page(int page_id) {
  if (page_id < 0 || page_id >= UI_PAGE_COUNT) return;
  cur_page = page_id;
  if (page_id != UI_PAGE_FILTER) asking_reset = false;
  draw();
}

void ui_filter_ask_reset(bool asking) {
  asking_reset = asking;
  draw();
}

void ui_info_ask_new_password(bool asking) {
  asking_new_pw = asking;
  draw();
}

void ui_info_ask_forget(bool asking) {
  asking_forget = asking;
  draw();
}

void ui_show_info(bool show) {
  if (asking_new_pw) ui_info_ask_new_password(false);          // closing or reopening the card withdraws the first tap
  if (asking_forget) ui_info_ask_forget(false);
  if (show) lv_obj_remove_flag(info, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(info, LV_OBJ_FLAG_HIDDEN);
}

void ui_show_rest(bool show) { show_if(rest, show); }
void ui_show_zones(bool show) {
  if (show) {
    int city = st.tz >= 0 ? st.tz : tz_find("Europe/London");
    z_page = (city < 0 ? 0 : city) / ZONES_A_PAGE;
    draw();
  }
  show_if(zones, show);
}
bool ui_saver_on(void) { return saver_on; }
void ui_show_saver(bool show) {
  if (saver_on == show) return;
  saver_on = show;
  show_if(saver, show);
  if (show) lv_timer_resume(sv_move_timer); else lv_timer_pause(sv_move_timer);
  draw();                        // starts or stops the moving air
}

static void chooser(int what, bool show) {
  w_open = show;
  if (show) {
    w_what = what;
    w_view = W_LIST; w_sent = false;
    search_again();
  }
  memset(w_pw, 0, sizeof w_pw);          // what was typed does not stay behind, shown or hidden
  draw();
  show_if(wifi, show);
}
void ui_show_wifi(bool show) { chooser(PICK_WIFI, show); }
void ui_show_printers(bool show) { chooser(PICK_PRN, show); }

void ui_wifi_preview(int view, const char *ssid, const char *typed) {
  w_what = PICK_WIFI; w_view = view; w_sent = false;
  snprintf(w_ssid, sizeof w_ssid, "%s", ssid);
  snprintf(w_pw, sizeof w_pw, "%s", typed);
  draw();
}

void ui_printer_preview(int view, const char *serial, const char *name, const char *typed) {
  w_what = PICK_PRN; w_view = view; w_sent = false;
  snprintf(p_serial, sizeof p_serial, "%s", serial);
  snprintf(p_name, sizeof p_name, "%s", name);
  snprintf(w_pw, sizeof w_pw, "%s", typed);
  draw();
}
