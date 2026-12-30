// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The reader of printer announcements against real, damaged and hostile packets (address and undefined-behaviour
// sanitizers on). Whatever arrives, it must not write outside its record and must not accept what is not a printer.
#include "../src/discovery_parse.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static const char GOOD[] =
  "NOTIFY * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nServer: UPnP/1.0\r\nLocation: 192.0.2.44\r\n"
  "NT: urn:bambulab-com:device:3dprinter:1\r\nUSN: 00M00A000000000\r\nCache-Control: max-age=1800\r\n"
  "DevModel.bambu.com: N7\r\nDevName.bambu.com: Workshop X2D\r\nDevSignal.bambu.com: -40\r\n\r\n";

static bool terminated(const char *s, size_t n) { return memchr(s, 0, n) != nullptr; }
static bool sound(const FoundPrinter &p) {
  return terminated(p.serial, sizeof p.serial) && terminated(p.ip, sizeof p.ip) && terminated(p.name, sizeof p.name) &&
         terminated(p.model, sizeof p.model) && discovery_is_ipv4(p.ip) && p.serial[0];
}

int main() {
  FoundPrinter p;
  CHECK(discovery_parse(GOOD, "192.0.2.9", &p));
  CHECK(!strcmp(p.serial, "00M00A000000000") && !strcmp(p.ip, "192.0.2.44") && !strcmp(p.name, "Workshop X2D") && !strcmp(p.model, "N7"));

  // no address of its own, or a bad one: where it came from
  std::string s = GOOD; s.replace(s.find("192.0.2.44"), 10, "example.org");
  CHECK(discovery_parse(s.c_str(), "192.0.2.9", &p) && !strcmp(p.ip, "192.0.2.9"));
  CHECK(!discovery_parse(s.c_str(), "not-an-address", &p));
  // not a printer; no serial; a serial with other characters in it
  s = GOOD; s.replace(s.find("bambulab-com"), 12, "someoneelse-");
  CHECK(!discovery_parse(s.c_str(), "192.0.2.9", &p));
  s = GOOD; s.replace(s.find("USN:"), 4, "XSN:");
  CHECK(!discovery_parse(s.c_str(), "192.0.2.9", &p));
  s = GOOD; s.replace(s.find("00M00A000000000"), 15, "00M/+#$..report");
  CHECK(!discovery_parse(s.c_str(), "192.0.2.9", &p));
  // over-long values are cut to fit, control characters do not survive, a cut Hangul name loses its broken end
  s = GOOD; s.replace(s.find("Workshop X2D"), 12, std::string(500, 'n'));
  CHECK(discovery_parse(s.c_str(), "192.0.2.9", &p) && strlen(p.name) == sizeof p.name - 1);
  s = GOOD; s.replace(s.find("Workshop X2D"), 12, "a\x01" "b\x1b[2Jc");
  CHECK(discovery_parse(s.c_str(), "192.0.2.9", &p) && !strpbrk(p.name, "\x01\x1b"));
  std::string hangul; for (int i = 0; i < 40; i++) hangul += "\xed\x94\x84";       // 120 bytes of a three-byte syllable
  s = GOOD; s.replace(s.find("Workshop X2D"), 12, hangul);
  CHECK(discovery_parse(s.c_str(), "192.0.2.9", &p) && strlen(p.name) % 3 == 0 && strlen(p.name) <= sizeof p.name - 1);
  CHECK(discovery_is_ipv4("0.0.0.0") && discovery_is_ipv4("255.255.255.255") && !discovery_is_ipv4("256.1.1.1") &&
        !discovery_is_ipv4("1.2.3") && !discovery_is_ipv4("1.2.3.4.5") && !discovery_is_ipv4("1.2.3.4 ") && !discovery_is_ipv4("") &&
        !discovery_is_ipv4("1..2.3") && !discovery_is_ipv4("0001.2.3.4"));

  // damaged packets: a good one with bytes changed, cut, or doubled; and pure noise
  srand(20261218);
  int accepted = 0;
  for (int round = 0; round < 200000; round++) {
    std::string m = GOOD;
    int kind = rand() % 5;
    if (kind == 0) { for (int k = rand() % 8 + 1; k > 0; k--) m[rand() % m.size()] = (char)(rand() % 255 + 1); }
    else if (kind == 1) m.resize(rand() % m.size());
    else if (kind == 2) { size_t at = rand() % m.size(); m.insert(at, m.substr(rand() % m.size())); if (m.size() > 699) m.resize(699); }
    else if (kind == 3) { m.resize(rand() % 699 + 1); for (auto &c : m) c = (char)(rand() % 255 + 1); if (rand() % 2) m.replace(0, std::min<size_t>(m.size(), 29), "bambulab-com:device:3dprinter"); }
    else { size_t at = m.find("DevName"); m.insert(at, std::string(rand() % 300, (char)(rand() % 255 + 1))); if (m.size() > 699) m.resize(699); }
    char from[24]; snprintf(from, sizeof from, rand() % 4 ? "192.0.2.%d" : "%d", rand() % 400);
    FoundPrinter q; memset(&q, 0x5A, sizeof q);
    // On the heap at its exact size, so that reading past the end is caught.
    char *pkt = (char *)malloc(m.size() + 1); memcpy(pkt, m.c_str(), m.size() + 1);
    if (discovery_parse(pkt, from, &q)) { accepted++; if (!sound(q)) { fails++; printf("FAIL: an unsound record was accepted (round %d)\n", round); break; } }
    free(pkt);
  }
  checks++;
  printf("%d checks, %d failed; of 200000 damaged packets %d were still accepted as sound records\n", checks, fails, accepted);
  return fails ? 1 : 0;
}
