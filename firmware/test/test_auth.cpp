// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC tests for the settings page's login rules (src/auth_core.*).
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include "../src/auth_core.h"

static int checks = 0, failed = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

// Stand-ins: a "hash" that is good enough to tell passwords and salts apart, and a counter for randomness.
static int stretch_calls = 0;
static void fake_stretch(const char *pw, const uint8_t salt[AUTH_SALT_LEN], uint8_t out[AUTH_HASH_LEN]) {
  stretch_calls++;
  uint32_t h = 2166136261u;
  for (int i = 0; i < AUTH_SALT_LEN; i++) h = (h ^ salt[i]) * 16777619u;
  for (const char *c = pw; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
  for (int i = 0; i < AUTH_HASH_LEN; i++) { h = h * 1664525u + 1013904223u; out[i] = (uint8_t)(h >> 24); }
}
static uint32_t rnd_state = 12345;
static void fake_random(uint8_t *b, size_t n) {
  for (size_t i = 0; i < n; i++) { rnd_state = rnd_state * 1103515245u + 12345u; b[i] = (uint8_t)(rnd_state >> 16); }
}

int main() {
  AuthRecord empty = {};
  char tok[AUTH_TOKEN_LEN + 1], tok2[AUTH_TOKEN_LEN + 1];

  {   // first start: a device password is made, shown, and has to be saved
    AuthCore a; a.begin(fake_stretch, fake_random, empty);
    CHECK(a.take_dirty());
    CHECK(!a.take_dirty());
    CHECK(strlen(a.record().shown) == AUTH_DEVICE_PW_LEN);
    for (const char *c = a.record().shown; *c; c++) CHECK(strchr("abcdefghjkmnpqrstuvwxyz23456789", *c) != nullptr);
    std::string pw = a.record().shown;

    CHECK(a.login(pw.c_str(), 1000, tok) == AUTH_OK);
    CHECK(strlen(tok) == AUTH_TOKEN_LEN);
    CHECK(a.check(tok, 2000));
    CHECK(!a.check("", 2000));
    CHECK(!a.check(nullptr, 2000));
    CHECK(!a.check("00000000000000000000000000000000", 2000));
    std::string longer = std::string(tok) + "0";
    CHECK(!a.check(longer.c_str(), 2000));

    // the stored record works after a restart, and no new password is made
    AuthCore b; b.begin(fake_stretch, fake_random, a.record());
    CHECK(!b.take_dirty());
    CHECK(pw == b.record().shown);
    CHECK(b.login(pw.c_str(), 5, tok2) == AUTH_OK);
    CHECK(!b.check(tok, 5));                               // sessions do not outlive a restart
  }

  {   // two towers do not share a password; neither do two regenerations
    AuthCore a, b; a.begin(fake_stretch, fake_random, empty); b.begin(fake_stretch, fake_random, empty);
    CHECK(strcmp(a.record().shown, b.record().shown) != 0);
    std::set<std::string> seen;
    for (int i = 0; i < 200; i++) { a.regenerate(); seen.insert(a.record().shown); }
    CHECK(seen.size() == 200);
  }

  {   // wrong passwords: a wait after five, nothing is looked at during it, a right one clears the count
    AuthCore a; a.begin(fake_stretch, fake_random, empty);
    std::string pw = a.record().shown;
    uint32_t t = 4294950000u;                              // close to where the 32-bit clock wraps
    for (int i = 0; i < AUTH_MAX_FAILS - 1; i++) CHECK(a.login("wrong-one", t += 100, tok) == AUTH_WRONG);
    CHECK(a.locked_ms(t) == 0);
    CHECK(a.login(pw.c_str(), t += 100, tok) == AUTH_OK);  // four wrong, then right: count back to zero
    for (int i = 0; i < AUTH_MAX_FAILS - 1; i++) CHECK(a.login("wrong-one", t += 100, tok) == AUTH_WRONG);
    CHECK(a.locked_ms(t) == 0);
    CHECK(a.login("wrong-one", t += 100, tok) == AUTH_WRONG);
    CHECK(a.locked_ms(t) == AUTH_LOCK_MS);
    int before = stretch_calls;
    CHECK(a.login(pw.c_str(), t + 1000, tok) == AUTH_LOCKED);          // even the right one waits
    CHECK(tok[0] == 0);
    CHECK(stretch_calls == before);                        // and costs the chip nothing
    CHECK(a.login(pw.c_str(), t + AUTH_LOCK_MS - 1, tok) == AUTH_LOCKED);
    uint32_t after = t + AUTH_LOCK_MS;                     // this is past the wrap
    CHECK(after < t);
    CHECK(a.locked_ms(after) == 0);
    CHECK(a.login("wrong-one", after, tok) == AUTH_WRONG);  // one more wrong one: straight back to waiting
    CHECK(a.locked_ms(after) == AUTH_LOCK_MS);
    CHECK(a.login(pw.c_str(), after + AUTH_LOCK_MS, tok) == AUTH_OK);
    CHECK(a.login("wrong-one", after + AUTH_LOCK_MS + 1, tok) == AUTH_WRONG);
    CHECK(a.locked_ms(after + AUTH_LOCK_MS + 1) == 0);     // the count started again from zero
  }

  {   // a wait that ended long ago does not come back when the clock wraps (sweep clears it)
    AuthCore a; a.begin(fake_stretch, fake_random, empty);
    for (int i = 0; i < AUTH_MAX_FAILS; i++) a.login("wrong-one", 1000, tok);
    CHECK(a.locked_ms(1000) > 0);
    a.sweep(1000 + AUTH_LOCK_MS);
    CHECK(a.locked_ms(1000u + 4294967295u) == 0);          // 49 days on: the same reading of the clock, almost
    CHECK(a.locked_ms(1000 + 5) == 0);
  }

  {   // odd input is simply wrong
    AuthCore a; a.begin(fake_stretch, fake_random, empty);
    CHECK(a.login("", 1, tok) == AUTH_WRONG);
    CHECK(a.login(nullptr, 2, tok) == AUTH_WRONG);
    std::string huge(5000, 'a');
    int before = stretch_calls;
    CHECK(a.login(huge.c_str(), 3, tok) == AUTH_WRONG);
    CHECK(stretch_calls == before);                        // too long to be a password: not hashed
  }

  {   // sessions: four at most, the one unused longest makes room; idle ones end; logout
    AuthCore a; a.begin(fake_stretch, fake_random, empty);
    std::string pw = a.record().shown;
    char t[5][AUTH_TOKEN_LEN + 1];
    for (int i = 0; i < 4; i++) CHECK(a.login(pw.c_str(), 1000 + i, t[i]) == AUTH_OK);
    CHECK(a.sessions() == 4);
    std::set<std::string> all(t, t + 4);
    CHECK(all.size() == 4);
    CHECK(a.check(t[0], 5000));                            // the first is used again, so the second is now the oldest
    CHECK(a.login(pw.c_str(), 6000, t[4]) == AUTH_OK);
    CHECK(a.sessions() == 4);
    CHECK(a.check(t[0], 6001) && !a.check(t[1], 6001) && a.check(t[2], 6001) && a.check(t[4], 6001));
    a.logout(t[2]);
    CHECK(!a.check(t[2], 6002) && a.sessions() == 3);
    CHECK(a.check(t[0], 6001 + AUTH_IDLE_MS - 1));
    CHECK(!a.check(t[3], 1003 + AUTH_IDLE_MS + 6000));     // not used since login
    a.sweep(6001 + 3 * AUTH_IDLE_MS);
    CHECK(a.sessions() == 0);
  }

  {   // changing the password
    AuthCore a; a.begin(fake_stretch, fake_random, empty);
    std::string pw = a.record().shown;
    a.take_dirty();
    CHECK(a.login(pw.c_str(), 10, tok) == AUTH_OK);
    CHECK(a.login(pw.c_str(), 11, tok2) == AUTH_OK);
    CHECK(a.change(pw.c_str(), "short", tok, 20) == AUTH_BAD_NEW);
    CHECK(a.change(pw.c_str(), std::string(64, 'x').c_str(), tok, 21) == AUTH_BAD_NEW);
    CHECK(a.change(pw.c_str(), nullptr, tok, 22) == AUTH_BAD_NEW);
    CHECK(a.change("not-the-one", "my new password", tok, 23) == AUTH_WRONG);
    CHECK(!a.take_dirty());
    CHECK(a.change(pw.c_str(), "my new password", tok, 24) == AUTH_OK);
    CHECK(a.take_dirty());
    CHECK(a.record().shown[0] == 0);                        // the user's own password is not shown
    CHECK(memmem(&a.record(), sizeof(AuthRecord), "my new password", 15) == nullptr);   // nor kept readable
    CHECK(a.check(tok, 25) && !a.check(tok2, 25));          // the other browser is logged out
    char t3[AUTH_TOKEN_LEN + 1];
    CHECK(a.login(pw.c_str(), 26, t3) == AUTH_WRONG);
    CHECK(a.login("my new password", 27, t3) == AUTH_OK);
    // wrong "current" passwords count toward the wait too
    for (int i = 0; i < AUTH_MAX_FAILS; i++) a.change("guess", "another password", tok, 100 + i);
    CHECK(a.change("my new password", "another password", tok, 200) == AUTH_LOCKED);

    // from the screen: a new device password, everybody out, no wait
    a.regenerate();
    CHECK(a.take_dirty());
    CHECK(strlen(a.record().shown) == AUTH_DEVICE_PW_LEN);
    CHECK(a.locked_ms(201) == 0);
    CHECK(!a.check(tok, 201) && a.sessions() == 0);
    CHECK(a.login("my new password", 202, t3) == AUTH_WRONG);
    CHECK(a.login(a.record().shown, 203, t3) == AUTH_OK);
  }

  {   // a damaged record (set, but shown not ended) does not read past its end
    AuthRecord r = {};
    r.set = true;
    memset(r.shown, 'a', sizeof r.shown);
    AuthCore a; a.begin(fake_stretch, fake_random, r);
    CHECK(strlen(a.record().shown) == AUTH_DEVICE_PW_LEN);
  }

  CHECK(auth_equal("abc", "abc", 3) && !auth_equal("abc", "abd", 3) && auth_equal("", "", 0));
  printf("%d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
