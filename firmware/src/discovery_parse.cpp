// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "discovery_parse.h"
#include <string.h>
#include <strings.h>

// Copies the value of the header `key` (matched without regard to case) out of a packet.
static bool header(const char *pkt, const char *key, char *out, size_t n) {
  size_t klen = strlen(key);
  for (const char *line = pkt; line && *line; ) {
    if (!strncasecmp(line, key, klen) && line[klen] == ':') {
      const char *v = line + klen + 1;
      while (*v == ' ' || *v == '\t') v++;
      size_t i = 0;
      while (v[i] && v[i] != '\r' && v[i] != '\n' && i < n - 1) { out[i] = v[i]; i++; }
      out[i] = 0;
      return i > 0;
    }
    line = strchr(line, '\n');
    if (line) line++;
  }
  return false;
}

bool discovery_is_ipv4(const char *s) {
  if (!s) return false;
  for (int part = 0; part < 4; part++) {
    int digits = 0, v = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; if (++digits > 3) return false; }
    if (!digits || v > 255) return false;
    if (part < 3) { if (*s != '.') return false; s++; }
  }
  return *s == 0;
}

// A serial number is letters and digits. Anything else in that place is not taken: the text ends up in an MQTT topic,
// in the settings and on the screen.
static bool plain_serial(const char *s) {
  if (!*s) return false;
  for (; *s; s++)
    if (!((*s >= '0' && *s <= '9') || (*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z'))) return false;
  return true;
}

// A name is shown on the screen and the web page: control characters are replaced, and a name cut in the middle of a
// multi-byte character loses that broken end.
static void tidy_text(char *s) {
  size_t n = strlen(s);
  for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] < 0x20 || s[i] == 0x7F) s[i] = ' ';
  size_t i = 0;
  while (i < n) {
    unsigned char c = (unsigned char)s[i];
    size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    bool ok = len > 0 && i + len <= n;
    for (size_t k = 1; ok && k < len; k++) ok = ((unsigned char)s[i + k] >> 6) == 2;
    if (!ok) { s[i] = 0; return; }
    i += len;
  }
}

bool discovery_parse(const char *pkt, const char *from_ip, FoundPrinter *out) {
  if (!pkt || !out || !strstr(pkt, "bambulab-com:device:3dprinter")) return false;
  FoundPrinter p;
  memset(&p, 0, sizeof p);
  if (!header(pkt, "USN", p.serial, sizeof p.serial) || !plain_serial(p.serial)) return false;
  // The address the packet names is used only when it reads as one; otherwise where it came from.
  if (!header(pkt, "Location", p.ip, sizeof p.ip) || !discovery_is_ipv4(p.ip)) {
    p.ip[0] = 0;
    if (from_ip && discovery_is_ipv4(from_ip)) strncpy(p.ip, from_ip, sizeof p.ip - 1);
  }
  if (!p.ip[0]) return false;
  header(pkt, "DevName.bambu.com", p.name, sizeof p.name);
  header(pkt, "DevModel.bambu.com", p.model, sizeof p.model);
  tidy_text(p.name);
  tidy_text(p.model);
  *out = p;
  return true;
}
