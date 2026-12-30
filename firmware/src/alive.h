// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Restarts the board when a part of the program has stood still for a minute (the printer connection: three). See alive_watch.h.
#ifndef ALIVE_H
#define ALIVE_H

#include "alive_watch.h"

void alive_begin();                 // call once at the start of setup()
void alive_beat(AlivePart part);    // from each part's own loop
// In words, when the last restart was made here; null otherwise.
const char *alive_restart_reason();

#endif
