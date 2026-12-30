// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "web_auth.h"
#include "settings.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>

AuthCore auth;

// PBKDF2-HMAC-SHA256. The count is what makes guessing a stolen hash slow; it also is how long a
// login keeps the main loop busy (the screen runs on its own task). Not timed on a real board
// yet: the first check after a start prints how long it took.
static const int STRETCH_ROUNDS = 5000;

void web_auth_random(uint8_t *buf, size_t n) { esp_fill_random(buf, n); }

static void stretch(const char *password, const uint8_t salt[AUTH_SALT_LEN], uint8_t out[AUTH_HASH_LEN]) {
  static bool timed = false;
  uint32_t t0 = millis();
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  // The crypto library of this core names the same function differently; the result is the same hash.
  int rc = mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const unsigned char *)password, strlen(password), salt, AUTH_SALT_LEN,
                                         STRETCH_ROUNDS, AUTH_HASH_LEN, out);
#else
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  int rc = mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  if (rc == 0)
    rc = mbedtls_pkcs5_pbkdf2_hmac(&ctx, (const unsigned char *)password, strlen(password), salt, AUTH_SALT_LEN,
                                   STRETCH_ROUNDS, AUTH_HASH_LEN, out);
  mbedtls_md_free(&ctx);
#endif
  // If hashing ever fails, the answer must not be something predictable that would then match.
  if (rc != 0) esp_fill_random(out, AUTH_HASH_LEN);
  if (!timed) { timed = true; Serial.printf("[Auth] One password check takes %u ms\n", (unsigned)(millis() - t0)); }
}

static const char *NS = "fumetower";

static void store() {
  if (settings_erased()) return;            // a factory reset is under way: nothing goes back into flash
  const AuthRecord &r = auth.record();
  Preferences nvs;
  nvs.begin(NS, false);
  nvs.putBytes("w_salt", r.salt, AUTH_SALT_LEN);
  nvs.putBytes("w_hash", r.hash, AUTH_HASH_LEN);
  nvs.putString("w_shown", r.shown);
  nvs.end();
}

void web_auth_begin() {
  AuthRecord r = {};
  Preferences nvs;
  nvs.begin(NS, true);
  bool have = nvs.getBytesLength("w_salt") == AUTH_SALT_LEN && nvs.getBytesLength("w_hash") == AUTH_HASH_LEN;
  if (have) {
    nvs.getBytes("w_salt", r.salt, AUTH_SALT_LEN);
    nvs.getBytes("w_hash", r.hash, AUTH_HASH_LEN);
    String shown = nvs.getString("w_shown", "");
    if (shown.length() == AUTH_DEVICE_PW_LEN) strcpy(r.shown, shown.c_str());
    r.set = true;
  }
  nvs.end();
  auth.begin(stretch, web_auth_random, r);
  if (auth.take_dirty()) {
    store();
    Serial.println("[Auth] Made a password for the settings page; it is on the screen (Setup, Wi-Fi tile)");
  }
}

void web_auth_loop() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if ((uint32_t)(now - last) >= 30000) { last = now; auth.sweep(now); }
  if (auth.take_dirty()) store();
}
