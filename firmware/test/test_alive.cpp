// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC tests for the watch over the program's own parts (src/alive_watch.h). Build and run: sh test/run.sh
#include <cstdio>
#include "../src/alive_watch.h"

static int failed = 0, checked = 0;
#define CHECK(cond) do { checked++; if (!(cond)) { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main() {
  {                                                   // nothing has beaten yet: nothing is stuck, however late it is
    AliveWatch w;
    CHECK(w.stuck(0) == -1);
    CHECK(w.stuck(10000000) == -1);
  }
  {                                                   // each part against its own limit
    AliveWatch w;
    for (int p = 0; p < ALIVE_PARTS; p++) w.beat((AlivePart)p, 1000);
    CHECK(w.stuck(1000 + ALIVE_LIMIT_MS) == -1);
    CHECK(w.stuck(1001 + ALIVE_LIMIT_MS) == ALIVE_LOOP);
    w.beat(ALIVE_LOOP, 50000);
    CHECK(w.stuck(1001 + ALIVE_LIMIT_MS) == ALIVE_SCREEN);
    w.beat(ALIVE_SCREEN, 50000);
    CHECK(w.stuck(1001 + ALIVE_LIMIT_MS) == -1);      // the printer connection has three minutes
    w.beat(ALIVE_LOOP, 170000); w.beat(ALIVE_SCREEN, 170000);
    CHECK(w.stuck(1000 + ALIVE_PRINTER_LIMIT_MS) == -1);
    CHECK(w.stuck(1001 + ALIVE_PRINTER_LIMIT_MS) == ALIVE_PRINTER);
  }
  {                                                   // a part that never started is left alone
    AliveWatch w;
    uint32_t t = 0;
    for (; t < 3600000; t += 5000) { w.beat(ALIVE_LOOP, t); CHECK(w.stuck(t + 4999) == -1); }
  }
  {                                                   // millis() wraps round after 49 days
    AliveWatch w;
    w.beat(ALIVE_LOOP, 0xFFFFFF00u);
    CHECK(w.stuck(0x00000100u) == -1);
    CHECK(w.stuck(0xFFFFFF00u + ALIVE_LIMIT_MS + 1) == ALIVE_LOOP);
  }
  {                                                   // a beat that lands between reading the time and looking
    AliveWatch w;
    w.beat(ALIVE_LOOP, 5003);
    CHECK(w.stuck(5000) == -1);
  }
  {                                                   // the note kept over a restart: noise after a power cut is not believed
    AliveNote n = {0xDEADBEEF, 1, 2, 3};
    CHECK(!alive_valid(n));
    alive_set(n, ALIVE_PRINTER, 2);
    CHECK(alive_valid(n) && n.part == ALIVE_PRINTER && n.restarts == 2);
    uint32_t *w = (uint32_t *)&n;
    for (int i = 0; i < 4 * 32; i++) { w[i / 32] ^= 1u << (i % 32); CHECK(!alive_valid(n)); w[i / 32] ^= 1u << (i % 32); }
    CHECK(alive_valid(n));
  }
  printf("alive watch: %d checks, %d failed\n", checked, failed);
  return failed != 0;
}
