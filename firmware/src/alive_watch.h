// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Notices a part of the program that has stood still. Plain C++ with no hardware in it, so the same file is compiled
// into the firmware and into the PC tests (test/).
//
// The tower is meant to run for months with nobody looking. A crash restarts the board by itself, but a part that waits
// for something that never comes does not: the fan would keep its last speed, or the page its last numbers, for good.
// So each part says "still here" (beat) every time round its loop, and a part that has been silent for longer than its
// limit is reported. The limits are far above the longest wait each part has by design: the main loop never waits on
// the network, and one attempt to reach the printer, with its look at a refused certificate, ends within 45 seconds.
// The web server's task is not watched: a client that sends its request slowly may hold it for as long as it likes
// (state_lock.h), and nothing on the network should be able to restart the tower that way.
// A part is watched from its first beat on, so one that never started (a board without a working panel) is left alone.
#ifndef ALIVE_WATCH_H
#define ALIVE_WATCH_H

#include <stdint.h>

enum AlivePart { ALIVE_LOOP, ALIVE_SCREEN, ALIVE_PRINTER, ALIVE_PARTS };

#define ALIVE_LIMIT_MS         60000u
#define ALIVE_PRINTER_LIMIT_MS 180000u
#define ALIVE_MAX_RESTARTS     3          // restarts for this reason in a row; after that the board is left running as it is
#define ALIVE_GOOD_AFTER_MS    3600000u   // an hour without one: the count starts again

class AliveWatch {
 public:
  void beat(AlivePart p, uint32_t now_ms) { last_[p] = now_ms; seen_[p] = true; }
  // The part that has been silent for too long, or -1.
  int stuck(uint32_t now_ms) const {
    for (int p = 0; p < ALIVE_PARTS; p++) {
      uint32_t silent = now_ms - last_[p];                       // right when millis() wraps round after 49 days
      if (silent & 0x80000000u) continue;                        // the beat came in between: it is newer than now_ms
      if (seen_[p] && silent > (p == ALIVE_PRINTER ? ALIVE_PRINTER_LIMIT_MS : ALIVE_LIMIT_MS)) return p;
    }
    return -1;
  }

 private:
  // Each is written by one task and read by another; a 32-bit write is one step on this chip.
  volatile uint32_t last_[ALIVE_PARTS] = {};
  volatile bool seen_[ALIVE_PARTS] = {};
};

// What is kept over a restart, in memory that a restart does not clear but a power cut does.
struct AliveNote {
  uint32_t magic;           // anything else than ALIVE_MAGIC: never written, or the power was off
  uint32_t part;            // what stood still last time, ALIVE_PARTS for nothing
  uint32_t restarts;        // for this reason, in a row
  uint32_t check;           // guards against half a note
};
#define ALIVE_MAGIC 0x464D5457u

inline uint32_t alive_check(const AliveNote &n) { return n.magic ^ (n.part * 2654435761u) ^ (n.restarts * 40503u) ^ 0xA5A5A5A5u; }
inline bool alive_valid(const AliveNote &n) {
  return n.magic == ALIVE_MAGIC && n.part <= ALIVE_PARTS && n.restarts <= ALIVE_MAX_RESTARTS && n.check == alive_check(n);
}
inline void alive_set(AliveNote &n, uint32_t part, uint32_t restarts) {
  n.magic = ALIVE_MAGIC; n.part = part; n.restarts = restarts; n.check = alive_check(n);
}

#endif
