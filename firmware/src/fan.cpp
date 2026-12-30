// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "fan.h"
#include "board.h"
#include "pwm_compat.h"
#include <Arduino.h>
#include <esp_timer.h>

// LEDC channel 4 uses timer 2; the backlight (display.cpp) is on channel 2, timer 1, at another frequency.
static const int FAN_CHANNEL = 4;
static const int FAN_PWM_HZ = 25000;      // what 4-pin fans expect
static const int FAN_PWM_BITS = 10;
static const int RAMP_STEP_PCT = 2;       // per RAMP_EVERY_MS: 0 to 100 % takes five seconds,
static const uint32_t RAMP_EVERY_MS = 100;   // so the sound changes without a jump

static int target_pct = 0;
static int now_pct = 0;
static uint32_t last_ramp_ms = 0;

static volatile uint32_t tach_pulses = 0;     // since the last rpm reading
static volatile uint32_t tach_total = 0;      // since power-on
static int tach_pin = -1;
static int pwm_pin = FAN_PIN_PWM;
static int rpm = -1;
static uint32_t last_rpm_ms = 0;

// The tachometer wire lies beside the 25 kHz PWM wire and floats between pulses, so edges closer
// together than any fan can make them are dropped: 2 ms apart would be 15,000 rpm. This stops
// bursts, not a steady stream of coupled edges; an rpm figure far above the fan's own maximum on
// the screen is the sign of that (not seen on a real build yet: none has been made).
static const uint32_t TACH_MIN_GAP_US = 2000;
static volatile uint32_t tach_last_us = 0;

static void IRAM_ATTR on_tach() {
  uint32_t t = (uint32_t)esp_timer_get_time();
  if ((uint32_t)(t - tach_last_us) < TACH_MIN_GAP_US) return;
  tach_last_us = t;
  tach_pulses++;
  tach_total++;
}

// A bench build (-DFAN_DUMMY) is for a board with nothing wired to it: no pin is set up or driven, and the
// tachometer is made up from the speed asked for (20 rpm per percent), so the screens, the web page and the
// stalled-fan watch behave as with a healthy fan.
#ifdef FAN_DUMMY
static const int DUMMY_RPM_PER_PCT = 20;
#endif

static void write_pct(int pct) {
#ifdef FAN_DUMMY
  (void)pct;
  return;
#endif
  const int full = (1 << FAN_PWM_BITS) - 1;
  int duty = full * pct / 100;
  if (FAN_PWM_INVERTED) duty = full - duty;
  pwm_write(pwm_pin, FAN_CHANNEL, duty);
}

void fan_begin(int pwm, int pin) {
#ifdef FAN_DUMMY
  (void)pwm; (void)pin;
  tach_pin = FAN_PIN_TACH;                    // "a tachometer is there"; the pin itself is never touched
  rpm = 0;
  last_ramp_ms = last_rpm_ms = millis();
  return;
#endif
  if (!fan_pwm_pin_ok(pwm)) pwm = FAN_PIN_PWM;
  tach_pin = fan_pins_ok(pwm, pin) ? pin : -1;
  pwm_pin = pwm;
  pwm_begin(pwm_pin, FAN_CHANNEL, FAN_PWM_HZ, FAN_PWM_BITS);
  write_pct(0);
  if (tach_pin >= 0) {
    pinMode(tach_pin, INPUT_PULLUP);          // the fan's tachometer output only pulls down
    attachInterrupt(digitalPinToInterrupt(tach_pin), on_tach, FALLING);
    rpm = 0;
  }
  last_ramp_ms = last_rpm_ms = millis();
}

void fan_set_target(int pct) { target_pct = constrain(pct, 0, 100); }

void fan_loop() {
  uint32_t now = millis();
  if ((uint32_t)(now - last_ramp_ms) >= RAMP_EVERY_MS) {
    last_ramp_ms = now;
    if (now_pct != target_pct) {
      int step = constrain(target_pct - now_pct, -RAMP_STEP_PCT, RAMP_STEP_PCT);
      // From standstill go straight to the target: a slow rise through the lowest speeds can leave the fan stalled.
      now_pct = (now_pct == 0) ? target_pct : now_pct + step;
      write_pct(now_pct);
    }
  }
  if (tach_pin >= 0 && (uint32_t)(now - last_rpm_ms) >= 1000) {
    uint32_t span = now - last_rpm_ms;
    last_rpm_ms = now;
#ifdef FAN_DUMMY
    rpm = now_pct * DUMMY_RPM_PER_PCT;
    tach_total += (uint32_t)((uint64_t)rpm * span / 30000);     // two pulses per turn
    return;
#endif
    noInterrupts();
    uint32_t n = tach_pulses;
    tach_pulses = 0;
    interrupts();
    rpm = (int)((uint64_t)n * 30000 / span);   // two pulses per turn: n / 2 turns in span ms
  }
}

int fan_pct() { return now_pct; }
int fan_rpm() { return rpm; }
uint32_t fan_pulses() { return tach_total; }
bool fan_has_tach() { return tach_pin >= 0; }
