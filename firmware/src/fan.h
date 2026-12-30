// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The tower's fan: a 4-pin PC fan. Its speed is set with a 25 kHz PWM signal on the fourth wire;
// the third wire gives two pulses per turn (optional, see board.h).
#ifndef FAN_H
#define FAN_H

#include <stdint.h>
#include "fan_pins.h"

// pwm_pin: one of fan_pwm_pin_ok()'s (anything else: the board's default). tach_pin: one of
// fan_tach_pin_ok()'s, or -1 for no tachometer (also when it names the PWM pin).
void fan_begin(int pwm_pin, int tach_pin);
void fan_set_target(int pct);   // 0-100; the output moves there gradually
void fan_loop();                // call often
int fan_pct();                  // what is being output now
int fan_rpm();                  // -1 when no tachometer pin is configured
uint32_t fan_pulses();          // tachometer pulses since power-on (wraps); for the stalled-fan watch
bool fan_has_tach();

#endif
