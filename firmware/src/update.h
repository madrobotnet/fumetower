// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// New firmware over the network. It comes from one of two places:
//   GitHub     once a day the tower reads the list that goes with the newest release of this project. When it names a
//              newer version, the tower's screen asks whether to update; "yes" downloads and installs it
//   a file     sent to the settings page by someone who is logged in there. When it has arrived and is sound, the
//              tower's screen asks whether to install it
// Nothing is installed without a tap on the screen. The settings page speaks plain HTTP: whoever can listen in on the
// network could take over a login there. A program of their own on the tower could then read out the Wi-Fi password
// and the printer's access code, so a login alone must not be enough for that.
//
// The flash has room for two programs. A new one is written beside the running one, checked, and started; if it does
// not prove itself (update_rules.h: update_trial), the tower goes back to the one before. The settings stay.
#ifndef UPDATE_H
#define UPDATE_H

#include "update_rules.h"

enum UpdateStage {
  UPDATE_NONE,
  UPDATE_ASK,          // waits for an answer on the screen
  UPDATE_LOADING,      // being received and written
  UPDATE_INSTALLED,    // the restart into it follows at once
  UPDATE_FAILED,       // an update started on the screen did not work; the running version stays
  UPDATE_WENT_BACK     // the last one did not prove itself; this is the version before it
};

struct UpdateStatus {
  UpdateStage stage;
  bool from_file;                     // sent to the settings page, not from GitHub
  char version[UPDATE_VERSION_LEN];   // the version all this is about
  int pct;                            // while UPDATE_LOADING
  UpdateWhy why;                      // after UPDATE_FAILED
  char newest[UPDATE_VERSION_LEN];    // what GitHub has, as of the last look; "" when it was not read yet
  bool newer;                         // and that is newer than what runs here
  bool looking;                       // a look at GitHub is going on
  UpdateWhy look;                     // how the last one ended
  bool on_trial;                      // the running version has not proved itself yet
};

const char *update_board();           // the name of the board this program is for, as in the release's list

// All of these with the state lock held (state_lock.h), except where it says otherwise.
void update_begin();                                                // in setup(), after the settings
// From the main loop. printing: a print is going on (or was when the connection to the printer was lost), or the air is
// still being cleared after one; the tower is not restarted then. screen: it started. online: on the user's network.
// reachable: there, or on the tower's own setup network.
void update_loop(bool printing, bool screen, bool online, bool reachable);
void update_keep();                   // the running version has proved itself (also before a restart someone asked for)
void update_status(UpdateStatus *out);
void update_answer(bool yes);         // the tap on the screen: install it, or not now (it also puts a message away)
bool update_look();                   // read GitHub's list now, whatever the clock says; the answer shows in the status
// Whether a file of this size could be taken now.
UpdateWhy update_file_ready(size_t size);

// Receiving a file, for the web server's task: called one after the other, WITHOUT the state lock, because writing
// takes a while. After anything but UPDATE_OK it is over and update_file_abort() is not needed.
UpdateWhy update_file_begin(size_t size);
UpdateWhy update_file_write(const uint8_t *data, size_t n);
UpdateWhy update_file_end();
void update_file_abort();

#endif
