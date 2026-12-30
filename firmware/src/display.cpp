// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Screen, touch and backlight of the Sunton ESP32-8048S043C, and the task that runs LVGL.
//
// LVGL runs in its own task so the screen keeps answering while the main loop waits on the
// network (a TLS handshake with a printer can take seconds). The two sides meet in two places:
//   display_set_state()  the main loop hands over a copy of the state to draw
//   ui_actions_t         callbacks the UI calls from the LVGL task; main.cpp only stores the
//                        request there and acts on it in loop()
#include "display.h"
#include "board.h"
#include "clock_core.h"
#include "alive.h"
#include "pwm_compat.h"
#include <Arduino.h>
#include <esp_timer.h>
#include <Wire.h>
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_heap_caps.h"
#include "lvgl.h"

#define BACKLIGHT_CHANNEL   2          // LEDC channel 2 (timer 1); the fan uses channel 4 (timer 2)
// Backlight PWM. Measured on a Guition JC8048W550 (2026-12-17, the first board this ran on): the backlight lights only
// when each pulse is on for longer than about 0.35 ms. Dark: 63 % at 5 kHz (0.13 ms), 19 % at 1 kHz (0.19 ms),
// 6 % at 200 Hz (0.31 ms). Lit: 37 % at 1 kHz (0.38 ms), 19 % at 200 Hz (0.94 ms), and full on.
// So: three levels (the maker's choice, rather than five at a slower and more visible 200 Hz), at 500 Hz, the lowest
// 30 %: 0.6 ms a pulse. What the eye gets is the time beyond those 0.35 ms: roughly 12, 42 and 100 %.
// 5 kHz and five levels from 6 % until then. Not checked on the 4.3 inch Sunton board.
#ifndef BACKLIGHT_HZ
#define BACKLIGHT_HZ        500
#endif
// LVGL draws the screen in strips of this height. Each strip is copied into the frame in PSRAM while the panel is being
// fed from that same memory; on the first board a change of page made the picture jump for an instant, and a long copy
// was the suspect. Tried on that board (2026-12-17): 8 lines, at 16 and at 12.5 MHz, jumped just the same and showed
// the screen being painted from the top. So 48 stays; the jump needs another cure.
#ifndef DRAW_LINES
#define DRAW_LINES          48
#endif

static esp_lcd_panel_handle_t panel;
static SemaphoreHandle_t stateLock;
static ui_state_t pending;
static volatile bool pendingNew;
static volatile bool asleep;
static bool swallowTouch;              // the touch that woke the screen must not press a button
static uint8_t touchAddr;              // 0x5D or 0x14, whichever answers
static int shownLevel = -1;

static const uint8_t LEVEL_DUTY[UI_BRIGHT_MAX + 1] = {0, 77, 153, 255};      // off, 30, 60 and 100 %

static void backlight(int level) {     // 0 = off, 1..UI_BRIGHT_MAX
  if (level == shownLevel) return;
  shownLevel = level;
  pwm_write(LCD_PIN_BACKLIGHT, BACKLIGHT_CHANNEL, LEVEL_DUTY[constrain(level, 0, UI_BRIGHT_MAX)]);
}

// ---------------------------------------------------------------- panel
// The picture jumped for an instant whenever much of the screen was redrawn (first board, 2026-12-17): the panel is fed
// straight from the frame in PSRAM while the new picture is copied into that same memory. Shorter copies and a slower
// pixel clock did not cure it. The panel driver of ESP-IDF 5 (Arduino core 3) has two answers, used here when built
// with that core:
//   bounce buffers  the panel is fed from two small buffers in fast memory, refilled from the frame by an interrupt
//   PANEL_DOUBLE    two frames: LVGL draws into the one not being shown and they change places between two pictures,
//                   so a half-drawn screen is never shown either
#if ESP_ARDUINO_VERSION_MAJOR >= 3
#define PANEL_BOUNCE_LINES 10
#ifndef PANEL_CORE
#define PANEL_CORE 0          // the core whose interrupt feeds the panel; Wi-Fi lives on core 0, the drawing on core 1
#endif
#endif
#ifdef PANEL_DOUBLE
static SemaphoreHandle_t vsyncSem;
static bool IRAM_ATTR onVsync(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t *, void *) {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(vsyncSem, &woken);
  return woken == pdTRUE;
}
static void flushCb(lv_display_t *disp, const lv_area_t *, uint8_t *px) {
  if (lv_display_flush_is_last(disp)) {
    // px is the whole frame LVGL has just finished; the driver shows it from the next picture on.
    xSemaphoreTake(vsyncSem, 0);
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_W, LCD_H, px);
    xSemaphoreTake(vsyncSem, pdMS_TO_TICKS(100));      // LVGL must not draw into the other frame before it has left the screen
  }
  lv_display_flush_ready(disp);
}
#else
static void flushCb(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
  esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, px);
  lv_display_flush_ready(disp);
}
#endif

static bool panelBegin() {
  static const int data[16] = LCD_PINS_DATA;
  esp_lcd_rgb_panel_config_t cfg = {};
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  cfg.clk_src = LCD_CLK_SRC_DEFAULT;
#else
  cfg.clk_src = LCD_CLK_SRC_PLL160M;
#endif
  cfg.timings.pclk_hz = LCD_PCLK_HZ;
  cfg.timings.h_res = LCD_W;
  cfg.timings.v_res = LCD_H;
  cfg.timings.hsync_pulse_width = LCD_HSYNC_PULSE;
  cfg.timings.hsync_back_porch = LCD_HSYNC_BACK;
  cfg.timings.hsync_front_porch = LCD_HSYNC_FRONT;
  cfg.timings.vsync_pulse_width = LCD_VSYNC_PULSE;
  cfg.timings.vsync_back_porch = LCD_VSYNC_BACK;
  cfg.timings.vsync_front_porch = LCD_VSYNC_FRONT;
  cfg.timings.flags.pclk_active_neg = true;
  cfg.data_width = 16;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  cfg.bits_per_pixel = 16;
  cfg.dma_burst_size = 64;
  cfg.bounce_buffer_size_px = PANEL_BOUNCE_LINES * LCD_W;
#ifdef PANEL_DOUBLE
  cfg.num_fbs = 2;
#else
  cfg.num_fbs = 1;
#endif
#else
  cfg.sram_trans_align = 4;
  cfg.psram_trans_align = 64;
#endif
  cfg.hsync_gpio_num = LCD_PIN_HSYNC;
  cfg.vsync_gpio_num = LCD_PIN_VSYNC;
  cfg.de_gpio_num = LCD_PIN_DE;
  cfg.pclk_gpio_num = LCD_PIN_PCLK;
  for (int i = 0; i < 16; i++) cfg.data_gpio_nums[i] = data[i];
  cfg.disp_gpio_num = -1;
  cfg.flags.fb_in_psram = true;        // the 768 KB frame lives in PSRAM
#ifdef FAN_DUMMY
  // A bench build says what each step answered.
  esp_err_t e1 = esp_lcd_new_rgb_panel(&cfg, &panel);
  Serial.printf("[Diag] new_rgb_panel: %s, pixel clock %d Hz, PSRAM %u bytes (%u free), on core %d\n", esp_err_to_name(e1), (int)LCD_PCLK_HZ, (unsigned)ESP.getPsramSize(), (unsigned)ESP.getFreePsram(), (int)xPortGetCoreID());
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  Serial.printf("[Diag] Arduino core %d.%d.%d: bounce buffers of %d lines, %d frame(s), fed from core %d\n", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH, PANEL_BOUNCE_LINES, (int)cfg.num_fbs, PANEL_CORE);
#endif
  if (e1 != ESP_OK) return false;
  esp_err_t e2 = esp_lcd_panel_reset(panel), e3 = esp_lcd_panel_init(panel);
  Serial.printf("[Diag] panel reset: %s, init: %s\n", esp_err_to_name(e2), esp_err_to_name(e3));
  if (e2 != ESP_OK || e3 != ESP_OK) return false;
  // Eight colour bars straight to the panel, before LVGL draws anything: white, yellow, cyan, green, magenta, red, blue, black.
  static const uint16_t bar[8] = {0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000};
  uint16_t *line = (uint16_t *)heap_caps_malloc(LCD_W * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (line) {
    for (int x = 0; x < LCD_W; x++) line[x] = bar[x * 8 / LCD_W];
    esp_err_t e4 = ESP_OK;
    for (int y = 0; y < LCD_H && e4 == ESP_OK; y++) e4 = esp_lcd_panel_draw_bitmap(panel, 0, y, LCD_W, y + 1, line);
    heap_caps_free(line);
    Serial.printf("[Diag] colour bars drawn: %s. They stay for a second.\n", esp_err_to_name(e4));
    delay(1000);
  }
  return true;
#else
  if (esp_lcd_new_rgb_panel(&cfg, &panel) != ESP_OK) return false;
  if (esp_lcd_panel_reset(panel) != ESP_OK || esp_lcd_panel_init(panel) != ESP_OK) return false;
  return true;
#endif
}

// ---------------------------------------------------------------- touch (GT911, polled)
static bool gtRead(uint16_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(touchAddr);
  Wire.write(reg >> 8); Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)touchAddr, (int)n) != (int)n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static void gtWrite(uint16_t reg, uint8_t value) {
  Wire.beginTransmission(touchAddr);
  Wire.write(reg >> 8); Wire.write(reg & 0xFF); Wire.write(value);
  Wire.endTransmission();
}

static bool touchBegin() {
  pinMode(TOUCH_PIN_RST, OUTPUT);
  digitalWrite(TOUCH_PIN_RST, LOW); delay(20);
  digitalWrite(TOUCH_PIN_RST, HIGH); delay(120);
  Wire.begin(TOUCH_PIN_SDA, TOUCH_PIN_SCL, 400000);
  for (uint8_t a : {(uint8_t)0x5D, (uint8_t)0x14}) {   // the address depends on a pin level at reset
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { touchAddr = a; return true; }
  }
  return false;
}

// The chip is asked by a task of its own every 10 ms, not by LVGL's timer: while LVGL draws a whole screen (a change
// of language, a new page) its timers stand still for a few hundred ms, and a tap that began and ended in that time
// was never seen (board test, 2026-12-17: "the tap right after the screen changes is swallowed"). The task queues
// every down and up with its place; LVGL takes them one by one when it is back, so such a tap is still a tap.
struct TouchStep { int16_t x, y; bool down; };
static volatile uint8_t touchMostPoints;   // the most fingers the chip reported at once since it was last printed (bench builds)
static QueueHandle_t touchSteps;
static void touchTask(void *) {
  // The chip sets bit 7 of its status register when it has a new report (about every 10 ms while
  // a finger is down, and once with zero points when it lifts). Between reports the last answer
  // stands; a finger with no report for 150 ms is taken as lifted, in case that last one was missed.
  TouchStep now = {0, 0, false}, sent = {0, 0, false};
  uint32_t lastReport = 0;
  for (;;) {
    uint8_t status;
    if (touchAddr && gtRead(0x814E, &status, 1) && (status & 0x80)) {
      uint8_t points = status & 0x0F, p[4];
      if (points > touchMostPoints) touchMostPoints = points;
      if (points >= 1 && points <= 5 && gtRead(0x8150, p, 4)) {
        now.x = constrain((int)(p[0] | (p[1] << 8)), 0, LCD_W - 1);
        now.y = constrain((int)(p[2] | (p[3] << 8)), 0, LCD_H - 1);
        now.down = true;
      } else {
        now.down = false;
      }
      lastReport = millis();
      gtWrite(0x814E, 0);                // tell the chip the report was read
    } else if (now.down && millis() - lastReport > 150) {
      now.down = false;
    }
    // Downs and ups always go into the queue; a move only while there is room, so that a long drag during a slow
    // redraw cannot push an up out.
    bool edge = now.down != sent.down, moved = now.down && (now.x != sent.x || now.y != sent.y);
    if (edge || (moved && uxQueueSpacesAvailable(touchSteps) > 4)) {
      if (xQueueSend(touchSteps, &now, edge ? pdMS_TO_TICKS(50) : 0) == pdTRUE) sent = now;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

static void touchCb(lv_indev_t *, lv_indev_data_t *data) {
  static int16_t lastX, lastY;
  static bool down;
  TouchStep step;
  if (touchSteps && xQueueReceive(touchSteps, &step, 0) == pdTRUE) { lastX = step.x; lastY = step.y; down = step.down; }
  data->continue_reading = touchSteps && uxQueueMessagesWaiting(touchSteps) > 0;
  // The touch that wakes a dark screen does nothing else, except that it also puts the resting screen away:
  // otherwise it would take a second one to get back to the buttons.
  if (down && asleep) { asleep = false; swallowTouch = true; lv_display_trigger_activity(NULL); ui_show_saver(false); }
  if (!down) swallowTouch = false;
#ifdef FAN_DUMMY
  { static bool was; static int16_t x0, y0;                // bench builds say where every touch began and ended
    if (down && !was) { x0 = lastX; y0 = lastY; }
    if (!down && was) { Serial.printf("[Diag] touch from %d,%d to %d,%d, fingers reported: %d\n", x0, y0, lastX, lastY, (int)touchMostPoints); touchMostPoints = 0; }
    was = down; }
#endif
  data->point.x = lastX;
  data->point.y = lastY;
  data->state = (down && !swallowTouch) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// ---------------------------------------------------------------- LVGL task
static volatile bool benchRunning;
static void *drawBuf; static size_t drawBytes;      // the buffer LVGL draws into (not with PANEL_DOUBLE)
#ifdef FAN_DUMMY
// Bench builds say how long every larger redraw took, and at the start they time a full redraw with the draw buffer
// in different places and sizes: numbers from the board itself, to choose the regular build's settings by.
static void redrawTimed(lv_event_t *e) {
  static int64_t began;
  if (lv_event_get_code(e) == LV_EVENT_REFR_START) { began = esp_timer_get_time(); return; }
  int ms = (int)((esp_timer_get_time() - began) / 1000);
  if (ms >= 25 && !benchRunning) Serial.printf("[Diag] redraw took %d ms\n", ms);
}
#ifndef PANEL_DOUBLE
static int fullRedrawMs(int times) {
  lv_obj_invalidate(lv_screen_active()); lv_refr_now(NULL);            // the first one is not counted
  int64_t sum = 0;
  for (int i = 0; i < times; i++) {
    vTaskDelay(pdMS_TO_TICKS(5));                                        // the other tasks get their turn in between
    int64_t t0 = esp_timer_get_time();
    lv_obj_invalidate(lv_screen_active()); lv_refr_now(NULL);
    sum += esp_timer_get_time() - t0;
  }
  return (int)(sum / 1000 / times);
}
static void benchDraw() {
  // The comparison of buffer places and sizes that chose the settings (platformio.ini, 2026-12-18) is done; what is
  // left is one number per start, to notice when a change makes drawing slower. Run before the first real state.
  benchRunning = true;
  Serial.printf("[Diag] full redraw of the first screen (%u lines): %d ms\n", (unsigned)(drawBytes / (LCD_W * 2)), fullRedrawMs(3));
  benchRunning = false;
}
#endif
#endif
static void uiTask(void *) {
  ui_state_t now;
  bool have = false, wasPrinting = false, wasStalled = false, resting = false, wasSent = false;
#if defined(FAN_DUMMY) && !defined(PANEL_DOUBLE)
  benchDraw();
#endif
  for (;;) {
    alive_beat(ALIVE_SCREEN);
    if (pendingNew && xSemaphoreTake(stateLock, pdMS_TO_TICKS(20)) == pdTRUE) {
      now = pending; pendingNew = false; have = true;
      xSemaphoreGive(stateLock);
      // A fan that stops turning lights the screen as a touch would, day and night, and the minutes count from there.
      // So do the start and the end of a print where the screen goes dark by day too; the resting screen tells of them
      // by itself, and a screen that is to be dark at night stays dark.
      // Someone who sends firmware to the settings page is at hand and is asked at once. The question about a new version
      // on GitHub waits behind the resting screen until the next touch.
      bool sent = now.upd_file && (now.upd == UI_UPD_LOADING || now.upd == UI_UPD_ASK);
      if ((now.fan_stalled && !wasStalled) || (sent && !wasSent) || (wasPrinting != now.printing && now.rest_mode == UI_REST_OFF)) {
        lv_display_trigger_activity(NULL);
        ui_show_saver(false);
      }
      wasPrinting = now.printing; wasStalled = now.fan_stalled; wasSent = sent;
      ui_update(&now);
    }
    if (have) {
      // After the chosen minutes without a touch, printing or not, the screen rests: the icon and the state at the lowest
      // brightness, or darkness if that was chosen for the night or altogether. The resting screen can also be opened
      // by hand (Setup, "Show it now"), so it is closed by a touch and not by this.
      bool rest = now.sleep_min > 0 && !now.setup_mode && lv_display_get_inactive_time(NULL) > (uint32_t)now.sleep_min * 60000UL;
      if (rest && !resting) ui_show_saver(true);
      resting = rest;
      asleep = rest && (now.rest_mode == UI_REST_OFF || (now.rest_mode == UI_REST_NIGHT && clock_is_night(ui_local_minute(&now))));
      backlight(asleep ? 0 : ui_saver_on() ? 1 : now.brightness);
    }
    uint32_t wait = lv_timer_handler();
    vTaskDelay(pdMS_TO_TICKS(constrain((int)wait, 2, 16)));
  }
}

#if ESP_ARDUINO_VERSION_MAJOR >= 3
// With bounce buffers an interrupt copies every picture from the frame to the panel's buffers, about 30 MB a second.
// It runs on the core that set the panel up. That is made the other core here: this one draws the screen.
static SemaphoreHandle_t panelDone;
static bool panelOk;
static bool panelBeginOnOtherCore() {
  panelDone = xSemaphoreCreateBinary();
  xTaskCreatePinnedToCore([](void *) { panelOk = panelBegin(); xSemaphoreGive(panelDone); vTaskDelete(NULL); }, "panel", 8192, NULL, 5, NULL, PANEL_CORE);
  xSemaphoreTake(panelDone, portMAX_DELAY);
  vSemaphoreDelete(panelDone);
  return panelOk;
}
#define PANEL_BEGIN() panelBeginOnOtherCore()
#else
#define PANEL_BEGIN() panelBegin()
#endif

bool display_begin(const ui_actions_t *actions) {
  pwm_begin(LCD_PIN_BACKLIGHT, BACKLIGHT_CHANNEL, BACKLIGHT_HZ, 8);
#ifdef FAN_DUMMY
  pwm_write(LCD_PIN_BACKLIGHT, BACKLIGHT_CHANNEL, 255);     // a bench build shows its colour bars
#else
  pwm_write(LCD_PIN_BACKLIGHT, BACKLIGHT_CHANNEL, 0);
#endif
  if (!PANEL_BEGIN())
  { Serial.println("[Display] RGB panel did not start"); return false; }
  if (!touchBegin()) Serial.println("[Display] Touch chip did not answer (the screen works, taps do not)");
#ifdef FAN_DUMMY
  else Serial.printf("[Diag] touch chip answers at 0x%02X\n", touchAddr);
#endif

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });
  lv_display_t *disp = lv_display_create(LCD_W, LCD_H);
#ifdef PANEL_DOUBLE
  void *fb0 = NULL, *fb1 = NULL;
  if (esp_lcd_rgb_panel_get_frame_buffer(panel, 2, &fb0, &fb1) != ESP_OK || !fb0 || !fb1) { Serial.println("[Display] The panel gave no second frame"); return false; }
  vsyncSem = xSemaphoreCreateBinary();
  esp_lcd_rgb_panel_event_callbacks_t cbs = {};
  cbs.on_vsync = onVsync;
  esp_lcd_rgb_panel_register_event_callbacks(panel, &cbs, NULL);
#else
  size_t bytes = LCD_W * DRAW_LINES * 2;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  // The bounce buffers and the larger cache already take about 100 KB of the fast memory; with this buffer there as
  // well nothing was left for the rest of the program (a mutex could not be made and the board restarted).
  // -DDRAW_LINES_FAST=<lines> puts a (smaller) buffer into the fast memory after all: drawing into it is quicker,
  // if the build has the room (see LV_HEAP_PSRAM). Which is quicker on the board is what the bench build measures.
#ifdef DRAW_LINES_FAST
  bytes = LCD_W * DRAW_LINES_FAST * 2;
  void *buf = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf) { bytes = LCD_W * DRAW_LINES * 2; buf = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
#else
  void *buf = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
#else
  void *buf = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf) buf = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
  if (!buf) { Serial.println("[Display] No memory for the draw buffer"); return false; }
#endif
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
#ifdef PANEL_DOUBLE
  lv_display_set_buffers(disp, fb0, fb1, LCD_W * LCD_H * 2, LV_DISPLAY_RENDER_MODE_DIRECT);
#else
  lv_display_set_buffers(disp, buf, NULL, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  drawBuf = buf; drawBytes = bytes;
#endif
  lv_display_set_flush_cb(disp, flushCb);
#ifdef FAN_DUMMY
  lv_display_add_event_cb(disp, redrawTimed, LV_EVENT_REFR_START, NULL);
  lv_display_add_event_cb(disp, redrawTimed, LV_EVENT_REFR_READY, NULL);
#endif
  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchCb);
  // The touch chip is asked every 10 ms and the screen may be redrawn every 16 ms (LVGL's own default for both is 33 ms):
  // a tap is seen sooner and a dragged ring follows the finger more closely.
  lv_timer_set_period(lv_indev_get_read_timer(indev), 10);
  touchSteps = xQueueCreate(32, sizeof(TouchStep));
  // Above the screen task on the same core, so that it gets its turn in the middle of a redraw; it runs for well
  // under a millisecond every 10 ms.
  if (touchAddr && touchSteps) xTaskCreatePinnedToCore(touchTask, "touch", 4096, NULL, 3, NULL, 1);
  lv_timer_set_period(lv_display_get_refr_timer(disp), 16);

  ui_init(actions);
  stateLock = xSemaphoreCreateMutex();
  backlight(2);
  // One step above the main loop, which shares this core: when there is something to draw, drawing goes first.
  // The task sleeps between frames, so the loop still gets its turn.
  xTaskCreatePinnedToCore(uiTask, "ui", 12288, NULL, 2, NULL, 1);
  Serial.println("[Display] Screen started");
  return true;
}

void display_set_state(const ui_state_t *state) {
  if (!stateLock) return;
  if (xSemaphoreTake(stateLock, pdMS_TO_TICKS(50)) != pdTRUE) return;
  pending = *state;
  pendingNew = true;
  xSemaphoreGive(stateLock);
}
