// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "update.h"
#include "settings.h"
#include "state_lock.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#if ESP_ARDUINO_VERSION_MAJOR >= 3
#include <esp_app_desc.h>
#include <esp_crt_bundle.h>
#else
extern "C" esp_err_t esp_crt_bundle_attach(void *conf);   // core 2 hides ESP-IDF's header behind one of its own
#endif

#ifndef IDF_VER
#define IDF_VER ""
#endif
#define TEXT_(x) #x
#define TEXT(x) TEXT_(x)
#ifndef FW_BOARD
#error "Say which board this build is for: -DFW_BOARD=... in platformio.ini"
#endif
#ifdef FAN_DUMMY
#define BOARD TEXT(FW_BOARD) "-bench"        // drives no fan: no program for a tower
#else
#define BOARD TEXT(FW_BOARD)
#endif

// The description every image carries near its start. The framework's own says "arduino-lib-builder"; this one lets a
// tower recognise its own programs before it writes a byte. The builder adds the checksum of the program (its last
// field). Core 3 declares its own weak; for core 2 platformio.ini tells the linker to take the first one, which is this.
extern "C" const __attribute__((section(".rodata_desc"), used)) esp_app_desc_t esp_app_desc = {
  ESP_APP_DESC_MAGIC_WORD, 0, {},       // the word that marks a description, no secure version, reserved
  FW_VERSION, "FumeTower " BOARD, __TIME__, __DATE__, IDF_VER, {},
};

// Arduino's start-up code would declare a new version good before it has done anything. This keeps it on trial.
extern "C" bool verifyRollbackLater() { return true; }

const char *update_board() { return BOARD; }

static UpdateStatus st;               // guarded by the state lock, but for st.pct, which is only ever shown
static UpdateOffer offer;             // what GitHub has for this board, as of the last look
static UpdateOffer chosen;            // the one being asked about or downloaded: a later look does not change it
static bool printing_now;
static const esp_partition_t *ready;  // written and checked, waits for the tap
static uint32_t asked_since;          // a file waits since then
static uint32_t restart_at;
static uint32_t began;                // the trial counts from here
static uint32_t next_look, failures;  // next_look counts from the moment the network was there
static uint32_t net_since;
static char snoozed[UPDATE_VERSION_LEN];
static uint32_t snoozed_at;
static bool wanted;                   // the settings page asked for this look: "later" does not count for its result

static const uint32_t FILE_WAIT_MS = 600000;      // a file that nobody confirms is dropped after ten minutes
static const uint32_t FIRST_LOOK_MS = 60000;

// ---------------------------------------------------------------- what outlasts the restart
// Which version was started and from which half of the flash. If the tower comes up from the other half, the boot
// loader (or the trial) went back.
static const char *NS = "ft_update";
static char bad[UPDATE_VERSION_LEN];  // a version that did not prove itself here: not offered again

static void note(const char *key, const char *value) {
  if (settings_erased()) return;
  Preferences p;
  p.begin(NS, false);
  if (value[0]) p.putString(key, value); else p.remove(key);
  p.end();
}
static void read_note(Preferences &p, const char *key, char *out, size_t n) {
  String s = p.isKey(key) ? p.getString(key) : String();
  strncpy(out, s.c_str(), n - 1);
  out[n - 1] = 0;
}

void update_begin() {
  memset(&st, 0, sizeof st);
  began = millis();
  char tried[UPDATE_VERSION_LEN], half[17];
  Preferences p;
  p.begin(NS, false);
  read_note(p, "tried", tried, sizeof tried);
  read_note(p, "half", half, sizeof half);
  read_note(p, "bad", bad, sizeof bad);
  p.end();
  const esp_partition_t *run = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  st.on_trial = run && esp_ota_get_state_partition(run, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
  if (st.on_trial) Serial.printf("[Update] Version %s is on trial\n", FW_VERSION);
  if (tried[0] && run && strcmp(half, run->label) != 0) {
    Serial.printf("[Update] Version %s did not prove itself; back to %s\n", tried, FW_VERSION);
    st.stage = UPDATE_WENT_BACK;
    strcpy(st.version, tried);
    strcpy(bad, tried);
    note("bad", bad);
  } else if (tried[0] && !st.on_trial) {
    note("tried", "");
  }
}

// ---------------------------------------------------------------- writing an image
// One at a time: whoever has set the stage to UPDATE_LOADING owns it.
static struct {
  const esp_partition_t *to;
  esp_ota_handle_t handle;
  bool open;
  size_t total, got, head_n;
  uint8_t head[UPDATE_HEAD_BYTES];
  char version[UPDATE_VERSION_LEN];
} img;

static size_t slot_size() {
  const esp_partition_t *to = esp_ota_get_next_update_partition(nullptr);
  return to ? to->size : 0;
}

static void image_begin(size_t total) {
  memset(&img, 0, sizeof img);
  img.total = total;
  img.to = esp_ota_get_next_update_partition(nullptr);
}

static void image_abort() {
  if (img.open) esp_ota_abort(img.handle);
  img.open = false;
}

static UpdateWhy image_put(const uint8_t *data, size_t n) {
  if (img.got + n > img.total) return UPDATE_BAD_SIZE;
  img.got += n;
  if (!img.open) {                                  // nothing is written before the head has been looked at
    size_t take = min(n, sizeof img.head - img.head_n);
    memcpy(img.head + img.head_n, data, take);
    img.head_n += take; data += take; n -= take;
    if (img.head_n < sizeof img.head && img.got < img.total) return UPDATE_OK;
    UpdateWhy why = update_check_head(img.head, img.head_n, img.total, img.to ? img.to->size : 0, update_board(), img.version);
    if (why != UPDATE_OK) return why;
    esp_err_t e = esp_ota_begin(img.to, img.total, &img.handle);       // wipes the space first: a few seconds
    if (e != ESP_OK) { Serial.printf("[Update] Could not begin: %s\n", esp_err_to_name(e)); return UPDATE_FLASH; }
    img.open = true;
    if (esp_ota_write(img.handle, img.head, img.head_n) != ESP_OK) return UPDATE_FLASH;
  }
  if (n && esp_ota_write(img.handle, data, n) != ESP_OK) return UPDATE_FLASH;
  st.pct = (int)((uint64_t)img.got * 100 / img.total);
  return UPDATE_OK;
}

static UpdateWhy image_end() {
  if (!img.open || img.got != img.total) return UPDATE_DAMAGED;
  img.open = false;
  esp_err_t e = esp_ota_end(img.handle);                               // reads it back and compares its checksum
  if (e == ESP_OK) return UPDATE_OK;
  Serial.printf("[Update] What was written is not sound: %s\n", esp_err_to_name(e));
  return e == ESP_ERR_OTA_VALIDATE_FAILED ? UPDATE_DAMAGED : UPDATE_FLASH;
}

// With the state lock held.
static bool start_it(const esp_partition_t *part, const char *version) {
  note("tried", version);
  note("half", part->label);
  esp_err_t e = esp_ota_set_boot_partition(part);
  if (e != ESP_OK) {
    Serial.printf("[Update] Could not switch over: %s\n", esp_err_to_name(e));
    note("tried", "");
    return false;
  }
  if (!strcmp(version, bad)) { bad[0] = 0; note("bad", ""); }          // asked for in spite of it: a new chance
  Serial.printf("[Update] Version %s is in place, restarting into it\n", version);
  settings_save();
  usage_flush();
  st.stage = UPDATE_INSTALLED;
  restart_at = millis() + 2000;                                        // time for the screen and the page to say so
  return true;
}

// ---------------------------------------------------------------- GitHub
// Two connections one after the other, to github.com and to where it keeps the files, each with its certificate
// checked against the certificate authorities the framework carries. What is sent is the request and nothing about the
// tower, its owner or the printer.
static esp_err_t on_header(esp_http_client_event_t *e) {
  // A redirect may only lead to another address with a certificate.
  if (e->event_id == HTTP_EVENT_ON_HEADER && !strcasecmp(e->header_key, "Location"))
    *(bool *)e->user_data = !strncmp(e->header_value, "https://", 8);
  return ESP_OK;
}

// What it returns has its answer read up to the body, which is *length bytes long. Null: no such answer; *code is what
// the server said, 0 if there was none.
static esp_http_client_handle_t get(const char *file, int64_t *length, int *code) {
  bool safe = false;
  *code = 0;
  char url[160];
  snprintf(url, sizeof url, "%s%s", UPDATE_FROM, file);
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.user_agent = FW_NAME;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.event_handler = on_header;
  cfg.user_data = &safe;
  cfg.disable_auto_redirect = true;
  cfg.timeout_ms = 15000;
  cfg.buffer_size = 2048;
  cfg.buffer_size_tx = 2048;                         // the address of the file itself is about a thousand characters long
  esp_http_client_handle_t h = esp_http_client_init(&cfg);
  if (!h) return nullptr;
  for (int hop = 0; hop < 5; hop++) {
    safe = false;
    if (esp_http_client_open(h, 0) != ESP_OK) break;
    int64_t n = esp_http_client_fetch_headers(h);
    *code = esp_http_client_get_status_code(h);
    if (*code == 200 && n > 0) { *length = n; return h; }
    if (*code != 301 && *code != 302 && *code != 303 && *code != 307 && *code != 308) {
      Serial.printf("[Update] %s: answer %d\n", file, *code);
      break;
    }
    if (!safe || esp_http_client_set_redirection(h) != ESP_OK) break;
    esp_http_client_close(h);
  }
  esp_http_client_cleanup(h);
  return nullptr;
}

static UpdateWhy read_list(UpdateOffer *out) {
  int64_t n = 0;
  int code;
  esp_http_client_handle_t h = get("firmware.json", &n, &code);
  if (!h) return code == 404 ? UPDATE_NOT_FIRMWARE : UPDATE_NO_ANSWER;       // 404: a release without firmware
  UpdateWhy why = UPDATE_NO_ANSWER;
  char *body = n <= 4096 ? (char *)malloc((size_t)n) : nullptr;
  if (body) {
    int got = esp_http_client_read_response(h, body, (int)n);
    if (got == (int)n) why = update_read_list(body, (size_t)n, update_board(), out) ? UPDATE_OK : UPDATE_NOT_FIRMWARE;
    free(body);
  }
  esp_http_client_cleanup(h);
  return why;
}

static void look_task(void *) {
  static UpdateOffer found;
  UpdateWhy why = read_list(&found);
  {
    StateLock hold;
    st.looking = false;
    st.look = why;
    if (why == UPDATE_OK) {
      failures = 0;
      offer = found;
      strcpy(st.newest, offer.version);
      st.newer = update_is_newer(offer.version, FW_VERSION);
      Serial.printf("[Update] Newest on GitHub: %s\n", offer.version);
    } else {
      failures = why == UPDATE_NO_ANSWER ? failures + 1 : 0;
    }
    next_look = millis() + update_next_look_ms((int)failures);
    bool put_off = !wanted && ((snoozed[0] && !strcmp(snoozed, offer.version) && (uint32_t)(millis() - snoozed_at) < UPDATE_SNOOZE_MS) || !strcmp(bad, offer.version));
    wanted = false;
    if (why == UPDATE_OK && st.newer && !put_off && !st.on_trial && (st.stage == UPDATE_NONE || st.stage == UPDATE_FAILED)) {
      st.stage = UPDATE_ASK;
      st.from_file = false;
      ready = nullptr;
      chosen = offer;
      strcpy(st.version, chosen.version);
    }
  }
  vTaskDelete(nullptr);
}

static UpdateWhy download() {
  int64_t n = 0;
  int code;
  esp_http_client_handle_t h = get(chosen.file, &n, &code);
  if (!h) return UPDATE_NO_ANSWER;
  UpdateWhy why = UPDATE_OK;
  if (n != (int64_t)chosen.size) why = UPDATE_DAMAGED;
  static const int PIECE = 4096;
  uint8_t *buf = (uint8_t *)malloc(PIECE);
  if (!buf) why = UPDATE_FLASH;
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  image_begin(chosen.size);
  while (why == UPDATE_OK && img.got < img.total) {
    int got = esp_http_client_read(h, (char *)buf, (int)min((size_t)PIECE, img.total - img.got));
    if (got <= 0) { why = UPDATE_NO_ANSWER; break; }
    mbedtls_sha256_update(&sha, buf, (size_t)got);
    why = image_put(buf, (size_t)got);
    vTaskDelay(1);
  }
  uint8_t sum[32];
  mbedtls_sha256_finish(&sha, sum);
  mbedtls_sha256_free(&sha);
  free(buf);
  esp_http_client_cleanup(h);
  if (why == UPDATE_OK && memcmp(sum, chosen.sha256, sizeof sum) != 0) why = UPDATE_DAMAGED;
  if (why == UPDATE_OK && strcmp(img.version, chosen.version) != 0) why = UPDATE_DAMAGED;       // the list and the file disagree
  if (why == UPDATE_OK) return image_end();
  image_abort();
  return why;
}

static void load_task(void *) {
  UpdateWhy why = download();
  {
    StateLock hold;
    if (why == UPDATE_OK && printing_now) {          // a print has begun meanwhile: ask again when it is over
      ready = img.to;
      st.stage = UPDATE_ASK;
    } else if (why == UPDATE_OK && !start_it(img.to, img.version)) {
      why = UPDATE_FLASH;
    }
    if (why != UPDATE_OK) {
      Serial.printf("[Update] Not installed: %s\n", update_why_name(why));
      st.stage = UPDATE_FAILED;
      st.why = why;
    }
  }
  vTaskDelete(nullptr);
}

// The tasks live only as long as their work: the secure connection needs a large stack, and the fast memory it comes
// from is scarce.
static bool run_task(TaskFunction_t f) { return xTaskCreatePinnedToCore(f, "update", 10240, nullptr, 1, nullptr, 0) == pdPASS; }

bool update_look() {
  if (st.looking) { wanted = true; return true; }
  if (st.stage == UPDATE_LOADING || st.stage == UPDATE_INSTALLED) return false;
  st.looking = run_task(look_task);
  if (st.looking) wanted = true;
  return st.looking;
}

// ---------------------------------------------------------------- a file
UpdateWhy update_file_ready(size_t size) {
  if (st.on_trial) return UPDATE_ON_TRIAL;
  if (printing_now) return UPDATE_PRINTING;
  if (st.stage == UPDATE_LOADING || st.stage == UPDATE_INSTALLED || (st.stage == UPDATE_ASK && st.from_file)) return UPDATE_BUSY;
  if (size < UPDATE_HEAD_BYTES || size > slot_size()) return UPDATE_BAD_SIZE;
  return UPDATE_OK;
}

UpdateWhy update_file_begin(size_t size) {
  StateLock hold;
  UpdateWhy why = update_file_ready(size);
  if (why != UPDATE_OK) return why;
  st.stage = UPDATE_LOADING;
  st.from_file = true;
  st.version[0] = 0;
  st.pct = 0;
  ready = nullptr;
  image_begin(size);
  return UPDATE_OK;
}

void update_file_abort() {
  image_abort();
  StateLock hold;
  if (st.stage == UPDATE_LOADING && st.from_file) st.stage = UPDATE_NONE;
}

UpdateWhy update_file_write(const uint8_t *data, size_t n) {
  UpdateWhy why = image_put(data, n);
  if (why != UPDATE_OK) update_file_abort();
  return why;
}

UpdateWhy update_file_end() {
  UpdateWhy why = image_end();
  if (why != UPDATE_OK) { update_file_abort(); return why; }
  StateLock hold;
  ready = img.to;
  strcpy(st.version, img.version);
  st.stage = UPDATE_ASK;
  asked_since = millis();
  Serial.printf("[Update] A file with version %s waits for a tap on the screen\n", st.version);
  return UPDATE_OK;
}

// ---------------------------------------------------------------- the main loop's side
void update_answer(bool yes) {
  if (st.stage == UPDATE_FAILED || st.stage == UPDATE_WENT_BACK) {     // a message was read
    if (st.stage == UPDATE_WENT_BACK) note("tried", "");
    st.stage = UPDATE_NONE;
    return;
  }
  if (st.stage != UPDATE_ASK || (yes && printing_now)) return;
  if (!yes) {
    if (!st.from_file) { strcpy(snoozed, st.version); snoozed_at = millis(); }
    ready = nullptr;
    st.stage = UPDATE_NONE;
    return;
  }
  if (st.from_file || ready) {
    if (!ready || !start_it(ready, st.version)) { st.stage = UPDATE_FAILED; st.why = UPDATE_FLASH; }
    return;
  }
  st.stage = UPDATE_LOADING;
  st.pct = 0;
  if (!run_task(load_task)) { st.stage = UPDATE_FAILED; st.why = UPDATE_FLASH; }
}

void update_status(UpdateStatus *out) { *out = st; }

void update_keep() {
  if (!st.on_trial) return;
  st.on_trial = false;
  esp_err_t e = esp_ota_mark_app_valid_cancel_rollback();
  note("tried", "");
  Serial.printf("[Update] Version %s has proved itself: %s\n", FW_VERSION, esp_err_to_name(e));
}

void update_loop(bool printing, bool screen, bool online, bool reachable) {
  uint32_t now = millis();
  printing_now = printing;
  if (restart_at && (int32_t)(now - restart_at) >= 0) { delay(100); ESP.restart(); }
  if (st.on_trial) {
    switch (update_trial(now - began, screen, reachable)) {
      case TRIAL_PASSED:
        update_keep();
        break;
      case TRIAL_FAILED:
        Serial.println("[Update] This version did not get as far as it should: going back");
        settings_save();
        usage_flush();
        esp_ota_mark_app_invalid_rollback_and_reboot();
        update_keep();                                                 // still here: there is nothing to go back to
        break;
      case TRIAL_GOING_ON:
        break;
    }
  }
  if (st.stage == UPDATE_ASK && st.from_file && (uint32_t)(now - asked_since) >= FILE_WAIT_MS) update_answer(false);
  // The daily look at GitHub.
  if (!online) { net_since = 0; return; }
  if (!net_since) {
    net_since = now ? now : 1;
    if (!next_look) next_look = now + FIRST_LOOK_MS;
  }
  if (!settings.update_look || st.looking || st.on_trial || printing || st.stage != UPDATE_NONE) return;
  if ((int32_t)(now - next_look) < 0) return;
  st.looking = run_task(look_task);
  if (!st.looking) next_look = now + update_next_look_ms(1);
}
