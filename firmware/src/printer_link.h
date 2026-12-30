// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The connection to the printer. A Bambu Lab printer runs a small MQTT broker on port 8883 (TLS);
// the user name is "bblp" and the password is the LAN access code shown on the printer's screen.
// It publishes its status on device/<serial>/report. Nothing here goes through the internet.
//
// The connection lives in its own task, because a TLS handshake can block for seconds and the
// screen, the fan and the web page must not wait for it.
#ifndef PRINTER_LINK_H
#define PRINTER_LINK_H

#include "printer_state.h"
#include <stdint.h>

enum LinkError {
  LINK_OK,
  LINK_ERR_NONE_YET,     // not tried yet
  LINK_ERR_UNREACHABLE,  // nothing answered at that address
  LINK_ERR_CERTIFICATE,  // something answered, but not a Bambu printer with this serial number
  LINK_ERR_ACCESS_CODE,  // the printer refused the access code
  LINK_ERR_MQTT,         // connected, then the broker said no for another reason
  LINK_ERR_SILENT        // connected, but no report arrived for too long
};

struct LinkStatus {
  bool configured;
  bool connected;          // connected and a report arrived recently
  LinkError error;         // why not, when not connected
  PrinterState printer;
  uint32_t reports;        // how many reports were read since boot
  uint32_t last_report_bytes;
  uint32_t generation;     // which printer_link_configure() call this status belongs to
};

void printer_link_begin();
// Takes a copy of the connection details and reconnects with them. Empty host, serial or code: disconnect.
// Returns the number LinkStatus.generation carries once the link task has taken these details over.
uint32_t printer_link_configure(const char *host, const char *serial, const char *access_code, bool verify_cert);
void printer_link_status(LinkStatus *out);   // safe from any task
const char *link_error_name(LinkError e);

#endif
