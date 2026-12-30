// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "discovery.h"
#include "discovery_parse.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

static WiFiUDP udp;
static bool listening = false;
static FoundPrinter found[DISCOVERY_MAX];
static int count = 0;

static const IPAddress GROUP(239, 255, 255, 250);
static const uint16_t PORT = 2021;
static const char *SERVICE = "urn:bambulab-com:device:3dprinter:1";

void discovery_begin() {
  if (listening || WiFi.status() != WL_CONNECTED) return;
  // Printers send to the broadcast address; joining the group as well costs nothing.
  listening = udp.beginMulticast(GROUP, PORT);
  if (!listening) listening = udp.begin(PORT);
  Serial.printf("[Discovery] %s on UDP %u\n", listening ? "Listening" : "Could not listen", PORT);
}

void discovery_search() {
  if (!listening) return;
  char msg[160];
  int n = snprintf(msg, sizeof msg,
                   "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 3\r\nST: %s\r\n\r\n", SERVICE);
  const IPAddress targets[] = {GROUP, IPAddress(255, 255, 255, 255)};
  for (const IPAddress &to : targets) {
    udp.beginPacket(to, PORT);
    udp.write((const uint8_t *)msg, n);
    udp.endPacket();
  }
}

void discovery_loop() {
  if (!listening) return;
  for (int guard = 0; guard < 4; guard++) {
    int size = udp.parsePacket();
    if (size <= 0) return;
    char pkt[700];
    int n = udp.read((uint8_t *)pkt, sizeof pkt - 1);
    // Drop whatever did not fit: the UDP class refuses the next packet until this one is fully read,
    // so one oversized packet would otherwise stop discovery for good.
    udp.flush();
    if (n <= 0) continue;
    pkt[n] = 0;
    FoundPrinter p;
    if (!discovery_parse(pkt, udp.remoteIP().toString().c_str(), &p)) continue;
    p.seen_ms = millis();

    int slot = -1, oldest = 0;
    for (int i = 0; i < count; i++) {
      if (!strcmp(found[i].serial, p.serial)) { slot = i; break; }
      if ((uint32_t)(p.seen_ms - found[i].seen_ms) > (uint32_t)(p.seen_ms - found[oldest].seen_ms)) oldest = i;
    }
    if (slot < 0) slot = count < DISCOVERY_MAX ? count++ : oldest;
    found[slot] = p;
  }
}

int discovery_count() { return count; }
const FoundPrinter *discovery_at(int i) { return (i >= 0 && i < count) ? &found[i] : nullptr; }

const FoundPrinter *discovery_by_serial(const char *serial) {
  for (int i = 0; i < count; i++)
    if (!strcmp(found[i].serial, serial)) return &found[i];
  return nullptr;
}
