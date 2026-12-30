// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "auth_core.h"
#include <string.h>

// No look-alikes (0/O, 1/l/I): this is read off a small screen and typed on a phone.
static const char ALPHABET[] = "abcdefghjkmnpqrstuvwxyz23456789";
static const size_t ALPHABET_LEN = sizeof ALPHABET - 1;        // 31

bool auth_equal(const void *a, const void *b, size_t n) {
  const volatile uint8_t *x = (const volatile uint8_t *)a;
  const volatile uint8_t *y = (const volatile uint8_t *)b;
  uint8_t diff = 0;
  for (size_t i = 0; i < n; i++) diff |= (uint8_t)(x[i] ^ y[i]);
  return diff == 0;
}

void AuthCore::begin(AuthStretch stretch, AuthRandom random, const AuthRecord &stored) {
  stretch_ = stretch;
  random_ = random;
  rec_ = stored;
  rec_.shown[AUTH_DEVICE_PW_LEN] = 0;
  memset(sessions_, 0, sizeof sessions_);
  fails_ = 0;
  locked_ = false;
  dirty_ = false;
  if (!rec_.set) make_device_password();
}

void AuthCore::set_password(const char *password) {
  random_(rec_.salt, AUTH_SALT_LEN);
  stretch_(password, rec_.salt, rec_.hash);
  rec_.set = true;
  dirty_ = true;
}

void auth_random_chars(AuthRandom random, char *out, size_t n) {
  // Bytes too high to map evenly are thrown away: a plain "byte % 31" would favour some characters.
  size_t have = 0;
  while (have < n) {
    uint8_t b[16];
    random(b, sizeof b);
    for (size_t i = 0; i < sizeof b && have < n; i++)
      if (b[i] < 256 - 256 % ALPHABET_LEN) out[have++] = ALPHABET[b[i] % ALPHABET_LEN];
  }
  out[n] = 0;
}

void AuthCore::make_device_password() {
  char pw[AUTH_DEVICE_PW_LEN + 1];
  auth_random_chars(random_, pw, AUTH_DEVICE_PW_LEN);
  set_password(pw);
  memcpy(rec_.shown, pw, sizeof rec_.shown);
}

bool AuthCore::matches(const char *password) const {
  if (!password || !rec_.set) return false;
  size_t len = strnlen(password, AUTH_PW_MAX + 1);
  if (len == 0 || len > AUTH_PW_MAX) return false;
  uint8_t h[AUTH_HASH_LEN];
  stretch_(password, rec_.salt, h);
  return auth_equal(h, rec_.hash, AUTH_HASH_LEN);
}

void AuthCore::fail(uint32_t now_ms) {
  if (fails_ < AUTH_MAX_FAILS) fails_++;
  if (fails_ >= AUTH_MAX_FAILS) { locked_ = true; lock_start_ms_ = now_ms; }
}

uint32_t AuthCore::locked_ms(uint32_t now_ms) const {
  if (!locked_) return 0;
  uint32_t gone = now_ms - lock_start_ms_;                    // right across the 49-day wrap of the clock
  return gone >= AUTH_LOCK_MS ? 0 : AUTH_LOCK_MS - gone;
}

int AuthCore::find(const char *token) const {
  if (!token || strnlen(token, AUTH_TOKEN_LEN + 1) != AUTH_TOKEN_LEN) return -1;
  int hit = -1;
  for (int i = 0; i < AUTH_SESSIONS; i++)                    // every slot is compared, whichever matches
    if (sessions_[i].used && auth_equal(sessions_[i].token, token, AUTH_TOKEN_LEN)) hit = i;
  return hit;
}

AuthResult AuthCore::login(const char *password, uint32_t now_ms, char token_out[AUTH_TOKEN_LEN + 1]) {
  token_out[0] = 0;
  sweep(now_ms);
  if (locked_ms(now_ms)) return AUTH_LOCKED;                  // not even looked at: guessing gains nothing during the wait
  if (!matches(password)) { fail(now_ms); return AUTH_WRONG; }
  fails_ = 0;
  locked_ = false;

  int slot = -1;
  for (int i = 0; i < AUTH_SESSIONS; i++) if (!sessions_[i].used) { slot = i; break; }
  if (slot < 0) {                                             // all taken: the one unused longest makes room
    slot = 0;
    for (int i = 1; i < AUTH_SESSIONS; i++)
      if ((uint32_t)(now_ms - sessions_[i].last_ms) > (uint32_t)(now_ms - sessions_[slot].last_ms)) slot = i;
  }
  uint8_t raw[AUTH_TOKEN_LEN / 2];
  random_(raw, sizeof raw);
  static const char HEX_DIGITS[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof raw; i++) {
    sessions_[slot].token[2 * i] = HEX_DIGITS[raw[i] >> 4];
    sessions_[slot].token[2 * i + 1] = HEX_DIGITS[raw[i] & 15];
  }
  sessions_[slot].token[AUTH_TOKEN_LEN] = 0;
  sessions_[slot].used = true;
  sessions_[slot].last_ms = now_ms;
  memcpy(token_out, sessions_[slot].token, AUTH_TOKEN_LEN + 1);
  return AUTH_OK;
}

bool AuthCore::check(const char *token, uint32_t now_ms) {
  int i = find(token);
  if (i < 0) return false;
  if ((uint32_t)(now_ms - sessions_[i].last_ms) >= AUTH_IDLE_MS) { sessions_[i].used = false; return false; }
  sessions_[i].last_ms = now_ms;
  return true;
}

void AuthCore::logout(const char *token) {
  int i = find(token);
  if (i >= 0) memset(&sessions_[i], 0, sizeof sessions_[i]);
}

void AuthCore::end_all(const char *keep_token) {
  int keep = find(keep_token);
  for (int i = 0; i < AUTH_SESSIONS; i++)
    if (i != keep) memset(&sessions_[i], 0, sizeof sessions_[i]);
}

AuthResult AuthCore::change(const char *current, const char *next, const char *keep_token, uint32_t now_ms) {
  sweep(now_ms);
  if (locked_ms(now_ms)) return AUTH_LOCKED;
  size_t n = next ? strnlen(next, AUTH_PW_MAX + 1) : 0;
  if (n < AUTH_PW_MIN || n > AUTH_PW_MAX) return AUTH_BAD_NEW;
  if (!matches(current)) { fail(now_ms); return AUTH_WRONG; }
  fails_ = 0;
  set_password(next);
  rec_.shown[0] = 0;                                          // the user's own password is never shown or kept readable
  end_all(keep_token);
  return AUTH_OK;
}

void AuthCore::regenerate() {
  make_device_password();
  end_all(nullptr);
  fails_ = 0;
  locked_ = false;
}

void AuthCore::sweep(uint32_t now_ms) {
  for (int i = 0; i < AUTH_SESSIONS; i++)
    if (sessions_[i].used && (uint32_t)(now_ms - sessions_[i].last_ms) >= AUTH_IDLE_MS) memset(&sessions_[i], 0, sizeof sessions_[i]);
  // A wait that is over is cleared here, so that it cannot come back to life when the clock wraps.
  // The count stays: the next wrong password starts the wait again at once.
  if (locked_ && (uint32_t)(now_ms - lock_start_ms_) >= AUTH_LOCK_MS) locked_ = false;
}

int AuthCore::sessions() const {
  int n = 0;
  for (int i = 0; i < AUTH_SESSIONS; i++) n += sessions_[i].used;
  return n;
}
