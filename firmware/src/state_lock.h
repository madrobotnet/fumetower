// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// One lock for everything that both the main loop and the web server's task touch: the settings,
// the login state, the list of printers found, the run-time counter.
//
// The web server runs on a task of its own because the library reads a request for as long as the
// client keeps sending, a byte at a time if the client likes. On the main loop that would let any
// device on the network stop the fan rules for as long as it pleased. Now a stalled request stalls
// only the web page. The lock is taken by a handler once the request has been read in full, and
// by the main loop for each pass; neither holds it while waiting on the network.
#ifndef STATE_LOCK_H
#define STATE_LOCK_H

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

extern SemaphoreHandle_t state_lock;      // created in setup(), before anything that uses it

struct StateLock {
  StateLock() { xSemaphoreTakeRecursive(state_lock, portMAX_DELAY); }
  ~StateLock() { xSemaphoreGiveRecursive(state_lock); }
  StateLock(const StateLock &) = delete;
  StateLock &operator=(const StateLock &) = delete;
};

#endif
