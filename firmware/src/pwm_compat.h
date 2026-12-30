// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// One way to say "PWM on this pin" for both generations of the Arduino core: 2.x names a channel in every call,
// 3.x names the pin. The channel is still chosen here, so that the fan and the backlight keep timers of their own.
#ifndef PWM_COMPAT_H
#define PWM_COMPAT_H

#include <Arduino.h>

static inline bool pwm_begin(int pin, int channel, uint32_t hz, int bits) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  return ledcAttachChannel(pin, hz, bits, channel);
#else
  bool ok = ledcSetup(channel, hz, bits) != 0;
  ledcAttachPin(pin, channel);
  return ok;
#endif
}

static inline void pwm_write(int pin, int channel, uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(channel, duty);
#endif
}

#endif
