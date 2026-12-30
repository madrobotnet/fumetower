// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Pins of the Sunton ESP32-8048S043C (ESP32-S3-WROOM-1 N16R8, 4.3" 800x480 RGB panel, GT911 touch).
// Panel pins and timings agree between two sources read on 2026-11-29: the board definition in
// rzeldent/platformio-espressif32-sunton (esp32-8048S043C.json) and the ESPHome device page
// (devices.esphome.io/devices/sunton-esp32-8048s043c), and with the vendor schematic mirrored in the
// first of those repositories. (That board file names the first five data pins "R" where the others
// say "B"; the D0..D15 order is the same.) The pixel clock differs between them
// (12.5 MHz and 16 MHz, the latter marked "unsure"); 12.5 MHz is used here.
// Not checked on a real board yet.
#ifndef BOARD_H
#define BOARD_H

#define LCD_W            800
#define LCD_H            480
// A build can set another pixel clock (platformio.ini): the 5 inch Guition JC8048W550 has the same pins and,
// by the one source found for it (the KlipperScreen-esp notes), wants 16 MHz. Not checked on either board.
#ifndef LCD_PCLK_HZ
#define LCD_PCLK_HZ      12500000
#endif
#define LCD_PIN_PCLK     42
#define LCD_PIN_HSYNC    39
#define LCD_PIN_VSYNC    41
#define LCD_PIN_DE       40
// Data lines D0..D15 for RGB565: five blue, six green, five red.
#define LCD_PINS_DATA    {8, 3, 46, 9, 1,  5, 6, 7, 15, 16, 4,  45, 48, 47, 21, 14}
#define LCD_HSYNC_PULSE  4
#define LCD_HSYNC_BACK   8
#define LCD_HSYNC_FRONT  8
#define LCD_VSYNC_PULSE  4
#define LCD_VSYNC_BACK   8
#define LCD_VSYNC_FRONT  8
#define LCD_PIN_BACKLIGHT 2

#define TOUCH_PIN_SDA    19
#define TOUCH_PIN_SCL    20
#define TOUCH_PIN_RST    38

// The fan's signal wires go to header P4, 4 pins: 1 GND, 2 3.3V, 3 GPIO17, 4 GPIO18 (printed beside the
// socket). 5 inch board (JC8048W550): the 1.25 mm cable in the box fits, checked on one board. 4.3 inch
// board (ESP32-8048S043C): JST-SH 1.0 mm by the vendor's schematic, and the cable in the box does not fit.
// This is the default; the web page can move it to a pin of header P2 (settings.pwm_pin, fan_pins.h).
#define FAN_PIN_PWM      17
// Tachometer (the fan's third wire): two pulses per turn. Vendor schematic: GPIO18 - R17 (0 ohm) -
// touch chip INT, R5 10 k pull-up to 3.3 V, and the resistive version's touch chip where fitted.
// R17 is reported open on shipped boards (a photo of a 2022 board, esp3d.io), but one board file
// assumes the interrupt is on 18. Not checked on a board.
// This is the default; the web page can move it to another pin or switch it off (settings.tach_pin).
#define FAN_PIN_TACH     18
// The PWM wire is driven straight from the pin (push-pull, 3.3 V). 1 only if a stage that turns
// the signal upside down is put in between; a level shifter such as a BSS138 module does not.
#define FAN_PWM_INVERTED 0

#endif
