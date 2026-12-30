// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Screen, touch and backlight (display.cpp).
#ifndef DISPLAY_H
#define DISPLAY_H
#include "ui.h"

// Starts the panel, the touch chip and the LVGL task. `actions` must stay valid forever.
// Returns false when the panel could not be started; the firmware then runs without a screen.
bool display_begin(const ui_actions_t *actions);

// Hands the screen a new state to draw. Safe to call from the main loop at any time.
// Fill the struct after memset(&s, 0, sizeof s): the screen compares states byte by byte.
void display_set_state(const ui_state_t *state);

#endif
