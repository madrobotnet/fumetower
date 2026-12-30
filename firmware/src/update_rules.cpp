// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "update_rules.h"
#include <ArduinoJson.h>
#include <string.h>

const char *update_why_name(UpdateWhy w) {
  switch (w) {
    case UPDATE_OK:           return "ok";
    case UPDATE_NOT_FIRMWARE: return "not_firmware";
    case UPDATE_OTHER_BOARD:  return "other_board";
    case UPDATE_BAD_SIZE:     return "size";
    case UPDATE_DAMAGED:      return "damaged";
    case UPDATE_NO_ANSWER:    return "no_answer";
    case UPDATE_FLASH:        return "flash";
    case UPDATE_BUSY:         return "busy";
    case UPDATE_PRINTING:     return "printing";
    case UPDATE_ON_TRIAL:     return "on_trial";
  }
  return "?";
}

static bool version_char(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-';
}

// Three numbers with dots between, then nothing or "-" and a word. Returns false for anything else.
static bool version_parts(const char *s, uint32_t part[3], bool *test_build) {
  for (int i = 0; i < 3; i++) {
    if (*s < '0' || *s > '9') return false;
    uint32_t v = 0;
    int digits = 0;
    for (; *s >= '0' && *s <= '9'; s++) {
      if (++digits > 5) return false;
      v = v * 10 + (uint32_t)(*s - '0');
    }
    part[i] = v;
    if (i < 2 && *s++ != '.') return false;
  }
  *test_build = *s == '-';
  if (*s && !*test_build) return false;
  if (*test_build && !s[1]) return false;
  for (; *s; s++) if (!version_char(*s)) return false;
  return true;
}

bool update_is_newer(const char *offered, const char *running) {
  uint32_t a[3], b[3];
  bool ta, tb;
  if (!version_parts(offered, a, &ta) || !version_parts(running, b, &tb)) return false;
  for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
  return tb && !ta;
}

// Where things are in an image (Espressif's documentation, "App Image Format"): a header of 24 bytes, the header of
// the first segment (8 bytes), then the description of the program, which update.cpp fills in.
static const size_t DESC = 32, DESC_VERSION = DESC + 16, DESC_NAME = DESC + 48;
static const uint8_t IMAGE_MAGIC = 0xE9, CHIP_S3 = 9;

UpdateWhy update_check_head(const uint8_t *head, size_t n, size_t total, size_t space, const char *board, char version[UPDATE_VERSION_LEN]) {
  version[0] = 0;
  if (total == 0 || total > space) return UPDATE_BAD_SIZE;
  if (n < UPDATE_HEAD_BYTES || total < UPDATE_HEAD_BYTES) return UPDATE_NOT_FIRMWARE;
  if (head[0] != IMAGE_MAGIC || head[12] != CHIP_S3 || head[13] != 0) return UPDATE_NOT_FIRMWARE;
  static const uint8_t DESC_MAGIC[4] = {0x32, 0x54, 0xCD, 0xAB};
  if (memcmp(head + DESC, DESC_MAGIC, 4) != 0) return UPDATE_NOT_FIRMWARE;
  char name[33], ver[33];
  memcpy(name, head + DESC_NAME, 32); name[32] = 0;
  memcpy(ver, head + DESC_VERSION, 32); ver[32] = 0;
  static const char OURS[] = "FumeTower ";
  if (strncmp(name, OURS, sizeof OURS - 1) != 0) return UPDATE_NOT_FIRMWARE;
  if (strcmp(name + sizeof OURS - 1, board) != 0) return UPDATE_OTHER_BOARD;
  uint32_t part[3];
  bool test_build;
  if (strlen(ver) >= UPDATE_VERSION_LEN || !version_parts(ver, part, &test_build)) return UPDATE_NOT_FIRMWARE;
  if (head[23] != 1) return UPDATE_NOT_FIRMWARE;          // without the checksum at its end it could not be verified
  strcpy(version, ver);
  return UPDATE_OK;
}

static int hex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool update_read_list(const char *json, size_t n, const char *board, UpdateOffer *out) {
  memset(out, 0, sizeof *out);
  JsonDocument d;
  if (deserializeJson(d, json, n, DeserializationOption::NestingLimit(4)) != DeserializationError::Ok) return false;
  const char *version = d["version"] | "";
  JsonObjectConst b = d["boards"][board];
  const char *file = b["file"] | "", *sha = b["sha256"] | "";
  uint32_t size = b["size"] | 0u;
  uint32_t part[3];
  bool test_build;
  if (strlen(version) >= sizeof out->version || !version_parts(version, part, &test_build)) return false;
  // The name goes into an address: a plain file name and nothing else.
  size_t len = strlen(file);
  if (len == 0 || len >= sizeof out->file || file[0] == '.') return false;
  for (const char *c = file; *c; c++) if (!version_char(*c) && *c != '_') return false;
  if (size < UPDATE_HEAD_BYTES || strlen(sha) != 64) return false;
  for (int i = 0; i < 32; i++) {
    int hi = hex(sha[2 * i]), lo = hex(sha[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    out->sha256[i] = (uint8_t)(hi << 4 | lo);
  }
  strcpy(out->version, version);
  strcpy(out->file, file);
  out->size = size;
  return true;
}

uint32_t update_next_look_ms(int failures) {
  static const uint32_t HOUR = 3600000u;
  if (failures <= 0 || failures > 3) return 24 * HOUR;
  return HOUR << (failures - 1);
}
