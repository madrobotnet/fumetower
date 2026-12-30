// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Which pins the fan's two signal wires may be on. No Arduino code in here, so the PC tests use it as it is.
#ifndef FAN_PINS_H
#define FAN_PINS_H

// Header P4 (4 pins; plug sizes in board.h) carries GND, 3.3 V, GPIO17 and GPIO18: one plug for both wires, and the
// layout this firmware was written for. GPIO11-13 are the card slot's lines, on pins 2-4 of header
// P2 (1.25 mm, the cable in the box fits): free while no card is in. They are there for a board
// whose GPIO18 turns out to be wired to the touch chip, and for a build without a cable for P4.
// 11 and 13 have 10 k pull-ups on the board, 12 only the chip's own. P2 has no ground pin: ground
// then comes through the USB-C lead alone. P2 pin 1 is GPIO19, the touch data line, whatever is
// printed beside it. None of the P2 pins has been tried on a board.
inline bool fan_pwm_pin_ok(int pin) { return pin == 17 || pin == 11 || pin == 12 || pin == 13; }
inline bool fan_tach_pin_ok(int pin) { return pin == 18 || pin == 11 || pin == 12 || pin == 13; }

// A pair can be used when the PWM pin is one of its own, the tachometer pin is one of its own or -1
// (not connected), and the two are not the same pin.
inline bool fan_pins_ok(int pwm, int tach) {
  return fan_pwm_pin_ok(pwm) && (tach == -1 || (fan_tach_pin_ok(tach) && tach != pwm));
}

#endif
