// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The settings page and a small JSON interface, served on port 80 of this device.
// Anyone on the same network can open the page, but it shows and changes nothing before a login
// (web_auth.h). It never shows the access code or the Wi-Fi password, logged in or not.
#ifndef WEB_H
#define WEB_H

#include "fan_policy.h"

void web_begin();        // starts the server on a task of its own (state_lock.h)
void web_loop();         // call from the main loop: carries out a restart that was asked for, keeps the login state
// The main loop tells the web module what the fan is doing, for the status view.
void web_set_fan_reason(FanReason r);
void web_set_fan_stalled(bool stalled);
// True once after the user saved new connection details for the printer.
bool web_take_printer_changed();

#endif
