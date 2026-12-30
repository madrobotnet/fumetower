// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC tests for the rules about new firmware (src/update_rules.cpp). Build and run: sh test/run.sh
// With a file name as argument it also checks a real build: ./test/build/test_update .pio/build/jc8048w550/firmware.bin jc8048w550
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../src/update_rules.h"

static int failed = 0, checked = 0;
#define CHECK(cond) do { checked++; if (!(cond)) { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static std::vector<uint8_t> image(const char *name, const char *version) {
  std::vector<uint8_t> b(UPDATE_HEAD_BYTES, 0);
  b[0] = 0xE9; b[12] = 9; b[23] = 1;
  b[32] = 0x32; b[33] = 0x54; b[34] = 0xCD; b[35] = 0xAB;
  strncpy((char *)&b[48], version, 32);
  strncpy((char *)&b[80], name, 32);
  return b;
}
static const size_t SPACE = 0x640000, SIZE = 2300000;
static UpdateWhy head(const std::vector<uint8_t> &b, char *v, size_t total = SIZE) { return update_check_head(b.data(), b.size(), total, SPACE, "jc8048w550", v); }

static std::string list(const char *version, const char *file, const char *size, const std::string &sha) {
  return std::string("{\"version\":\"") + version + "\",\"boards\":{\"other\":{},\"jc8048w550\":{\"file\":\"" + file + "\",\"size\":" + size + ",\"sha256\":\"" + sha + "\"}}}";
}
static bool reads(const std::string &s, UpdateOffer *o) { return update_read_list(s.data(), s.size(), "jc8048w550", o); }

int main(int argc, char **argv) {
  // versions
  CHECK(update_is_newer("0.8.0", "0.7.2"));
  CHECK(update_is_newer("0.10.0", "0.9.9"));
  CHECK(update_is_newer("1.0.0", "0.99.99"));
  CHECK(update_is_newer("0.8.1", "0.8.0"));
  CHECK(!update_is_newer("0.8.0", "0.8.0"));
  CHECK(!update_is_newer("0.7.2", "0.8.0"));
  CHECK(update_is_newer("0.9.0", "0.9.0-voc1"));       // the finished version after its test build
  CHECK(!update_is_newer("0.9.0-voc1", "0.9.0"));
  CHECK(!update_is_newer("0.9.0-voc2", "0.9.0-voc1")); // test builds are never offered over one another
  CHECK(update_is_newer("0.9.1-voc1", "0.9.0"));
  const char *odd[] = {"", "1", "1.2", "1.2.", "1.2.3.4", "v1.2.3", "1.2.3 ", "a.b.c", "1.2.3-", "1.2.3-\n", "999999.0.0", "1..2", " 1.2.3", "1.2.3-a b"};
  for (const char *o : odd) { CHECK(!update_is_newer(o, "0.0.1")); CHECK(!update_is_newer("9.9.9", o)); }

  // the head of an image
  char v[UPDATE_VERSION_LEN];
  auto good = image("FumeTower jc8048w550", "0.9.0");
  CHECK(head(good, v) == UPDATE_OK && !strcmp(v, "0.9.0"));
  CHECK(head(good, v, 0) == UPDATE_BAD_SIZE && !v[0]);
  CHECK(head(good, v, SPACE) == UPDATE_OK);
  CHECK(head(good, v, SPACE + 1) == UPDATE_BAD_SIZE);
  CHECK(head(good, v, 100) == UPDATE_NOT_FIRMWARE);
  CHECK(head(image("FumeTower esp32-8048S043C", "0.9.0"), v) == UPDATE_OTHER_BOARD);
  CHECK(head(image("FumeTower jc8048w550-bench", "0.9.0-bench"), v) == UPDATE_OTHER_BOARD);
  CHECK(head(image("FumeTower ", "0.9.0"), v) == UPDATE_OTHER_BOARD);
  CHECK(head(image("arduino-lib-builder", "0.9.0"), v) == UPDATE_NOT_FIRMWARE);      // every build before 0.8.0 as well
  CHECK(head(image("FumeTower jc8048w550", "banana"), v) == UPDATE_NOT_FIRMWARE);
  CHECK(head(image("FumeTower jc8048w550", ""), v) == UPDATE_NOT_FIRMWARE);
  for (int at : {0, 12, 13, 23, 32, 33, 34, 35}) { auto b = good; b[at] ^= 0x40; CHECK(head(b, v) == UPDATE_NOT_FIRMWARE && !v[0]); }
  { auto b = good; memset(&b[48], '1', 64); CHECK(head(b, v) != UPDATE_OK); }          // no end to either text
  { auto b = good; b.resize(UPDATE_HEAD_BYTES - 1); CHECK(head(b, v) == UPDATE_NOT_FIRMWARE); }
  srand(7);
  for (int i = 0; i < 200000; i++) {                                                    // damaged heads: no crash, and never a wrong version
    auto b = good;
    for (int k = rand() % 6; k >= 0; k--) b[(size_t)rand() % b.size()] = (uint8_t)rand();
    if (head(b, v) == UPDATE_OK) CHECK(strlen(v) < UPDATE_VERSION_LEN && !memcmp(&b[80], "FumeTower jc8048w550", 21));
  }

  // the list of a release
  UpdateOffer o;
  std::string sha(64, 'a');
  CHECK(reads(list("0.9.0", "fumetower-0.9.0-jc8048w550-update.bin", "2300000", sha), &o));
  CHECK(!strcmp(o.version, "0.9.0") && !strcmp(o.file, "fumetower-0.9.0-jc8048w550-update.bin") && o.size == 2300000 && o.sha256[0] == 0xAA && o.sha256[31] == 0xAA);
  CHECK(!reads(list("0.9", "a.bin", "2300000", sha), &o));
  CHECK(!reads(list("0.9.0", "", "2300000", sha), &o));
  CHECK(!reads(list("0.9.0", "../../other/repo/a.bin", "2300000", sha), &o));          // only a name, never a path
  CHECK(!reads(list("0.9.0", "..", "2300000", sha), &o));
  CHECK(!reads(list("0.9.0", "a.bin?x=1", "2300000", sha), &o));
  CHECK(!reads(list("0.9.0", "a%2fb.bin", "2300000", sha), &o));
  CHECK(!reads(list("0.9.0", std::string(64, 'a').c_str(), "2300000", sha), &o));
  CHECK(!reads(list("0.9.0", "a.bin", "10", sha), &o));
  CHECK(!reads(list("0.9.0", "a.bin", "-5", sha), &o));
  CHECK(!reads(list("0.9.0", "a.bin", "\"big\"", sha), &o));
  CHECK(!reads(list("0.9.0", "a.bin", "2300000", std::string(63, 'a')), &o));
  CHECK(!reads(list("0.9.0", "a.bin", "2300000", std::string(63, 'a') + "g"), &o));
  CHECK(!reads("", &o));
  CHECK(!reads("[]", &o));
  CHECK(!reads("{\"version\":\"0.9.0\"}", &o));
  CHECK(!reads("{\"version\":\"0.9.0\",\"boards\":{\"other\":{\"file\":\"a.bin\"}}}", &o));
  CHECK(!reads("<html>Not Found</html>", &o));
  std::string whole = list("0.9.0", "a.bin", "2300000", sha);
  for (size_t n = 0; n < whole.size(); n++) CHECK(!reads(whole.substr(0, n), &o));
  for (int i = 0; i < 100000; i++) {
    std::string s = whole;
    for (int k = rand() % 4; k >= 0; k--) s[(size_t)rand() % s.size()] = (char)rand();
    if (reads(s, &o)) CHECK(strlen(o.file) < sizeof o.file && !strchr(o.file, '/') && strlen(o.version) < sizeof o.version);
  }

  // when to look again
  CHECK(update_next_look_ms(0) == 86400000u);
  CHECK(update_next_look_ms(1) == 3600000u);
  CHECK(update_next_look_ms(2) == 7200000u);
  CHECK(update_next_look_ms(3) == 14400000u);
  CHECK(update_next_look_ms(4) == 86400000u && update_next_look_ms(1000) == 86400000u);

  // the trial of a new version
  CHECK(update_trial(0, true, true) == TRIAL_GOING_ON);
  CHECK(update_trial(UPDATE_TRIAL_MS - 1, true, true) == TRIAL_GOING_ON);
  CHECK(update_trial(UPDATE_TRIAL_MS, true, true) == TRIAL_PASSED);
  CHECK(update_trial(UPDATE_TRIAL_MS, false, true) == TRIAL_GOING_ON);
  CHECK(update_trial(UPDATE_TRIAL_MS, true, false) == TRIAL_GOING_ON);
  CHECK(update_trial(UPDATE_TRIAL_MAX_MS - 1, true, false) == TRIAL_GOING_ON);
  CHECK(update_trial(UPDATE_TRIAL_MAX_MS, true, false) == TRIAL_FAILED);
  CHECK(update_trial(UPDATE_TRIAL_MAX_MS, false, true) == TRIAL_FAILED);
  CHECK(update_trial(UPDATE_TRIAL_MAX_MS, true, true) == TRIAL_PASSED);

  if (argc == 3) {                                                                       // a real build
    FILE *f = fopen(argv[1], "rb");
    CHECK(f != nullptr);
    if (f) {
      std::vector<uint8_t> b(UPDATE_HEAD_BYTES);
      CHECK(fread(b.data(), 1, b.size(), f) == b.size());
      fseek(f, 0, SEEK_END);
      size_t size = (size_t)ftell(f);
      fclose(f);
      UpdateWhy w = update_check_head(b.data(), b.size(), size, SPACE, argv[2], v);
      CHECK(w == UPDATE_OK);
      printf("%s: %s, version %s, %zu bytes\n", argv[1], update_why_name(w), v, size);
    }
  }
  printf("update rules: %d checks, %d failed\n", checked, failed);
  return failed ? 1 : 0;
}
