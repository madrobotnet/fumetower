// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// Reads one printer announcement (text in the style of SSDP) into a FoundPrinter. Plain C++, so the PC tests can throw
// damaged and hostile packets at it: these packets come from anything on the network.
#ifndef DISCOVERY_PARSE_H
#define DISCOVERY_PARSE_H
#include "discovery.h"

// `pkt` ends with a 0. `from_ip` is where the packet came from, used when it names no usable address of its own.
// False: not a printer's announcement, or one without a serial number. seen_ms is left for the caller.
bool discovery_parse(const char *pkt, const char *from_ip, FoundPrinter *out);
bool discovery_is_ipv4(const char *s);     // "a.b.c.d", each 0 to 255, nothing else

#endif
