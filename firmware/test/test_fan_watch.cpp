// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC tests for the stalled-fan watch (src/fan_watch.cpp). Build and run: sh test/run.sh
#include <cstdio>
#include <initializer_list>
#include "../src/fan_watch.h"
#include "../src/fan_pins.h"

static int failed = 0, checked = 0;
#define CHECK(cond) do { checked++; if (!(cond)) { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static const uint32_t TICK = 250;            // the main loop calls the watch four times a second

// Runs the watch for `ms`, the fan driven at `pct`, the tachometer giving `per_tick` pulses a call.
static bool run(FanWatch &w, uint32_t &now, uint32_t &pulses, uint32_t ms, int pct, uint32_t per_tick, bool enabled = true) {
  bool s = w.stalled();
  for (uint32_t t = 0; t < ms; t += TICK) { now += TICK; pulses += per_tick; s = w.step(now, pct, pulses, enabled); }
  return s;
}

int main() {
  {   // a healthy fan: 600 rpm is 20 pulses a second, five a tick
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(!run(w, now, n, 60000, 30, 5));
  }
  {   // never starts: warned once the start-up time is over, not before
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(!run(w, now, n, 4750, 30, 0));
    CHECK(run(w, now, n, 500, 30, 0));
    CHECK(run(w, now, n, 30000, 30, 0));
  }
  {   // stops while running: warned after more than three silent seconds, and cleared by itself when it turns again
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(!run(w, now, n, 20000, 50, 12));
    CHECK(!run(w, now, n, 3000, 50, 0));
    CHECK(run(w, now, n, 500, 50, 0));
    CHECK(!run(w, now, n, 250, 50, 12));
    CHECK(!run(w, now, n, 10000, 50, 12));
  }
  {   // a fan that is switched off is not a stalled fan
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(!run(w, now, n, 60000, 0, 0));
    CHECK(!run(w, now, n, 60000, 5, 0));          // under the lowest running speed: the P12 Pro stops below 5 %
  }
  {   // every start gets its start-up time again
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(!run(w, now, n, 10000, 30, 5));
    CHECK(!run(w, now, n, 10000, 0, 0));          // off: coasts down, silent
    CHECK(!run(w, now, n, 4750, 30, 0));          // on again, not turning yet
    CHECK(run(w, now, n, 500, 30, 0));
  }
  {   // the warning stays while the fan is off, and goes when the fan turns at the next start
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(run(w, now, n, 6000, 30, 0));
    CHECK(run(w, now, n, 60000, 0, 0));
    CHECK(!run(w, now, n, 500, 30, 5));
  }
  {   // one stray edge is not a turning fan
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(run(w, now, n, 6000, 30, 0));
    n += 1; now += TICK; CHECK(w.step(now, 30, n, true));
    n += 2; now += TICK; CHECK(!w.step(now, 30, n, true));
  }
  {   // switched off on the web page: no warning, and none left over when it is switched on again
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(run(w, now, n, 6000, 30, 0));
    CHECK(!run(w, now, n, 1000, 30, 0, false));
    CHECK(!run(w, now, n, 4750, 30, 0, true));
    CHECK(run(w, now, n, 500, 30, 0, true));
  }
  {   // the clock and the pulse counter wrap round
    FanWatch w; uint32_t now = 0xFFFFF000u, n = 0xFFFFFFF0u;
    CHECK(!run(w, now, n, 20000, 30, 5));
    CHECK(!run(w, now, n, 3000, 30, 0));
    CHECK(run(w, now, n, 500, 30, 0));
  }
  {   // slow fans: 200, 120 and 60 rpm give 1.7, 1 and 0.5 pulses a call on average; none of them is a stalled fan
    for (int rpm : {200, 120, 60}) {
      FanWatch w; uint32_t now = 1000, n = 0; bool ever = false; double acc = 0;
      for (uint32_t t = 0; t < 600000; t += TICK) {
        now += TICK; acc += rpm * 2 / 60.0 * TICK / 1000.0;
        uint32_t whole = (uint32_t)acc; acc -= whole; n += whole;
        ever = w.step(now, 30, n, true) || ever;
      }
      CHECK(!ever);
    }
  }
  {   // the result does not depend on how often the watch is called
    for (uint32_t tick : {50u, 250u, 900u}) {
      FanWatch w; uint32_t now = 1000, n = 0; bool s = false;
      for (uint32_t t = 0; t < 20000; t += tick) { now += tick; n += tick / 50; s = w.step(now, 30, n, true); }
      CHECK(!s);
      for (uint32_t t = tick; t <= 2900; t += tick) { now += tick; s = w.step(now, 30, n, true); }   // up to 2.9 silent seconds
      CHECK(!s);
      for (uint32_t t = 0; t < 2000; t += tick) { now += tick; s = w.step(now, 30, n, true); }
      CHECK(s);
    }
  }
  {   // two stray edges a second apart or more are not a turning fan either
    FanWatch w; uint32_t now = 1000, n = 0;
    CHECK(run(w, now, n, 6000, 30, 0));
    n += 1; CHECK(run(w, now, n, 1250, 30, 0));
    n += 1; CHECK(run(w, now, n, 250, 30, 0));
  }
  // The pins the fan's two wires may be on (fan_pins.h).
  CHECK(fan_pins_ok(17, 18));                 // the default: both on P4
  CHECK(fan_pins_ok(17, -1));                 // no tachometer
  CHECK(fan_pins_ok(12, 11) && fan_pins_ok(12, 13) && fan_pins_ok(11, 13));   // both on P2
  CHECK(fan_pins_ok(17, 11) && fan_pins_ok(13, 18));                          // one on each header
  CHECK(!fan_pins_ok(11, 11) && !fan_pins_ok(12, 12) && !fan_pins_ok(13, 13)); // both wires on one pin
  CHECK(!fan_pins_ok(18, -1) && !fan_pins_ok(18, 11));   // 18 is a tachometer pin only
  CHECK(!fan_pins_ok(17, 17) && !fan_pins_ok(11, 17));   // 17 is a PWM pin only
  CHECK(!fan_pins_ok(19, 18) && !fan_pins_ok(17, 19));   // P2 pin 1 is the touch data line
  CHECK(!fan_pins_ok(-1, 18) && !fan_pins_ok(0, -1) && !fan_pins_ok(17, 0) && !fan_pins_ok(17, -2));
  printf("fan watch: %d checks, %d failed\n", checked, failed);
  return failed ? 1 : 0;
}
