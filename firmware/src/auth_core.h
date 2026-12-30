// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Who may use the settings page: one password, a few sessions, and a brake on guessing.
//
// The rules live here, away from the chip, so the PC tests can run them:
//  - The first password is made up by the device (eight characters from its random source) and is
//    kept readable so that the tower's screen can show it. There is no password that is the same
//    on every tower.
//  - Once the user chooses their own, only a salted, stretched hash of it is kept, and the screen
//    stops showing a password.
//  - The screen can make a new device password at any time. Standing in front of the tower is
//    what proves ownership.
//  - After AUTH_MAX_FAILS wrong passwords in a row, nobody can try again for AUTH_LOCK_MS. Each
//    further wrong one starts that wait again. A right one clears the count.
//  - A successful login returns a random token. The page sends it with every request. Tokens are
//    kept in memory only, so a restart logs everybody out.
//
// Plain C++: time, randomness and the hash function are handed in.
#ifndef AUTH_CORE_H
#define AUTH_CORE_H

#include <stddef.h>
#include <stdint.h>

#define AUTH_SALT_LEN      16
#define AUTH_HASH_LEN      32
#define AUTH_DEVICE_PW_LEN 8
#define AUTH_PW_MIN        8          // for a password the user chooses
#define AUTH_PW_MAX        63
#define AUTH_TOKEN_LEN     32         // hex characters
#define AUTH_SESSIONS      4
#define AUTH_MAX_FAILS     5
#define AUTH_LOCK_MS       60000u
#define AUTH_IDLE_MS       (60u * 60u * 1000u)        // a session nobody used for this long ends (an open page asks every 2 s, which counts as use)

// What is kept in flash.
struct AuthRecord {
  bool set;                              // false: nothing stored yet
  uint8_t salt[AUTH_SALT_LEN];
  uint8_t hash[AUTH_HASH_LEN];
  char shown[AUTH_DEVICE_PW_LEN + 1];    // the device-made password; "" once the user chose their own
};

enum AuthResult { AUTH_OK, AUTH_WRONG, AUTH_LOCKED, AUTH_BAD_NEW };

typedef void (*AuthStretch)(const char *password, const uint8_t salt[AUTH_SALT_LEN], uint8_t out[AUTH_HASH_LEN]);
typedef void (*AuthRandom)(uint8_t *buf, size_t n);

class AuthCore {
 public:
  // `stored` is what was read from flash (or a record with set == false). When nothing usable is
  // stored, a device password is made and take_dirty() says so.
  void begin(AuthStretch stretch, AuthRandom random, const AuthRecord &stored);

  const AuthRecord &record() const { return rec_; }
  bool take_dirty() { bool d = dirty_; dirty_ = false; return d; }   // true once after the record changed: write it to flash

  AuthResult login(const char *password, uint32_t now_ms, char token_out[AUTH_TOKEN_LEN + 1]);
  bool check(const char *token, uint32_t now_ms);            // a live session; counts as use
  void logout(const char *token);
  // Changing needs the current password even with a session: a browser left open is not enough.
  // Every other session ends; `keep_token` (may be null) stays.
  AuthResult change(const char *current, const char *next, const char *keep_token, uint32_t now_ms);
  void regenerate();                                         // from the screen: new device password, every session ends, no wait
  void sweep(uint32_t now_ms);                               // call now and then: ends idle sessions and a finished wait
  uint32_t locked_ms(uint32_t now_ms) const;                 // how long until the next try is allowed; 0: now
  int sessions() const;

 private:
  struct Session { bool used; char token[AUTH_TOKEN_LEN + 1]; uint32_t last_ms; };
  bool matches(const char *password) const;
  void fail(uint32_t now_ms);
  void make_device_password();
  void set_password(const char *password);
  int find(const char *token) const;
  void end_all(const char *keep_token);

  AuthStretch stretch_ = nullptr;
  AuthRandom random_ = nullptr;
  AuthRecord rec_ = {};
  bool dirty_ = false;
  Session sessions_[AUTH_SESSIONS] = {};
  int fails_ = 0;
  bool locked_ = false;
  uint32_t lock_start_ms_ = 0;
};

// Writes n characters and a 0: lower-case letters and digits without look-alikes (no 0/o, 1/l/i),
// each equally likely.
void auth_random_chars(AuthRandom random, char *out, size_t n);

// True when both hold the same n bytes. Takes the same time whatever they hold.
bool auth_equal(const void *a, const void *b, size_t n);

#endif
