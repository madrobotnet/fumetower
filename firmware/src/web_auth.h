// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The settings page's password on the chip: where it is stored, how it is hashed, where its
// random numbers come from. The rules themselves are in auth_core.h.
#ifndef WEB_AUTH_H
#define WEB_AUTH_H

#include "auth_core.h"

extern AuthCore auth;              // used from the main loop only (web handlers and taps arrive there)

// Call after net_begin(): the chip's random source is only truly random once the radio is on.
void web_auth_begin();
void web_auth_loop();              // writes a changed password to flash, ends idle sessions
void web_auth_random(uint8_t *buf, size_t n);

#endif
