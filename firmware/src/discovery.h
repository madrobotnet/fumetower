// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Finds Bambu Lab printers on the local network. Each printer announces itself every few seconds
// with a small text packet (UDP port 2021, in the style of SSDP) that carries its serial number,
// address, name and model code. This module only listens; it sends one search request when asked.
#ifndef DISCOVERY_H
#define DISCOVERY_H

#include <stdint.h>

struct FoundPrinter {
  char serial[24];
  char ip[16];
  char name[65];
  char model[16];
  uint32_t seen_ms;
};

#define DISCOVERY_MAX 8

void discovery_begin();                 // call once Wi-Fi is up (safe to call again)
void discovery_loop();
void discovery_search();                // ask printers to answer now
int discovery_count();
const FoundPrinter *discovery_at(int i);
const FoundPrinter *discovery_by_serial(const char *serial);

#endif
