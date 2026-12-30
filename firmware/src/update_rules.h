// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// What the tower accepts as new firmware, when it asks, and when a new version counts as working. Plain C++ with no
// hardware in it, so the same file is compiled into the firmware and into the PC tests (test/).
//
// New firmware reaches the tower in two ways (update.h): from the project's releases on GitHub, or as a file sent to
// the settings page. Either way it is installed only after a tap on the tower's own screen.
#ifndef UPDATE_RULES_H
#define UPDATE_RULES_H

#include <stddef.h>
#include <stdint.h>

#define UPDATE_VERSION_LEN 32
#define UPDATE_HEAD_BYTES  288        // image header, first segment header and the description behind them

enum UpdateWhy {
  UPDATE_OK,
  UPDATE_NOT_FIRMWARE,     // the file is not a program for this kind of tower at all
  UPDATE_OTHER_BOARD,      // it is a FumeTower program, for another board
  UPDATE_BAD_SIZE,         // empty, or larger than the space for it
  UPDATE_DAMAGED,          // the checksum does not match, or less arrived than was announced
  UPDATE_NO_ANSWER,        // GitHub could not be reached, or the connection broke off
  UPDATE_FLASH,            // writing it failed
  UPDATE_BUSY,             // another update is being received or waits for an answer
  UPDATE_PRINTING,         // not while a print is going on or its air is being cleared
  UPDATE_ON_TRIAL          // the version running now is itself new and has not proved itself yet
};
const char *update_why_name(UpdateWhy w);      // for the settings page

// The first UPDATE_HEAD_BYTES of an image: is it a program for this chip, made for this board? `total` is the size of
// the whole file, `space` what the tower has room for. On UPDATE_OK its version is in `version`.
UpdateWhy update_check_head(const uint8_t *head, size_t n, size_t total, size_t space, const char *board, char version[UPDATE_VERSION_LEN]);

// "0.8.0" is newer than "0.7.2"; "0.8.0" is newer than its own test builds ("0.8.0-voc1"). Anything that does not
// read as a version is never newer.
bool update_is_newer(const char *offered, const char *running);

// The list that goes with a release (firmware.json, written by tools/make_release.py).
struct UpdateOffer {
  char version[UPDATE_VERSION_LEN];
  char file[64];           // a plain file name in the same release
  uint32_t size;
  uint8_t sha256[32];
};
// False when the list does not read, or has nothing (sound) for this board.
bool update_read_list(const char *json, size_t n, const char *board, UpdateOffer *out);

// When to look for a new version: a minute after the network is there, then once a day; after a failure an hour later,
// then two, then four, then once a day.
uint32_t update_next_look_ms(int failures);

// "Later" on the tower's screen: the same version is not brought up again for a week.
#define UPDATE_SNOOZE_MS 604800000u

// A new version is on trial after its first start. It has proved itself once it has run for two minutes with the screen
// up and the network (or its own setup network) there, which is what the next update needs. If that has not come about
// after ten minutes, the tower goes back to the version before. A crash or a restart during the trial has the same
// result: the boot loader then starts the version before.
enum UpdateTrial { TRIAL_GOING_ON, TRIAL_PASSED, TRIAL_FAILED };
#define UPDATE_TRIAL_MS      120000u
#define UPDATE_TRIAL_MAX_MS  600000u
inline UpdateTrial update_trial(uint32_t up_ms, bool screen, bool network) {
  if (up_ms >= UPDATE_TRIAL_MS && screen && network) return TRIAL_PASSED;
  return up_ms >= UPDATE_TRIAL_MAX_MS ? TRIAL_FAILED : TRIAL_GOING_ON;
}

#endif
