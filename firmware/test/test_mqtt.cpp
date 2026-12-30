// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// PC tests for the way printer_link.cpp uses the MQTT library: the copy in lib/PubSubClient with
// a Stream that receives the payload, and WaitWatch for spotting a packet that stopped half way.
// Built with the address sanitizer (test/run.sh), so writing past a buffer fails the run.
#include <Arduino.h>
#include <PubSubClient.h>
#include <cstdio>
#include <string>
#include <vector>
#include "../src/wait_watch.h"

uint32_t fake_ms = 1000;
static int checks = 0, failed = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static const uint32_t TIMEOUT_S = 3;   // SOCKET_TIMEOUT_S in printer_link.cpp

// A connection whose bytes arrive on a schedule: byte i can be read from due[i] on.
// available() feeds the WaitWatch exactly as PatientTls does.
struct FakeClient : Client {
  std::vector<uint8_t> rx;
  std::vector<uint32_t> due;
  size_t pos = 0;
  bool up = true;
  WaitWatch watch;
  void feed(const std::vector<uint8_t> &bytes, uint32_t gap_ms = 0, size_t every = 1) {
    uint32_t t = due.empty() ? fake_ms : due.back();
    for (size_t i = 0; i < bytes.size(); i++) {
      if (gap_ms && i && i % every == 0) t += gap_ms;
      rx.push_back(bytes[i]);
      due.push_back(t);
    }
  }
  int ready() const { size_t n = pos; while (n < rx.size() && due[n] <= fake_ms) n++; return (int)(n - pos); }
  int available() override { int n = up ? ready() : 0; watch.note(n > 0, millis()); return n; }
  int read() override { return ready() > 0 ? rx[pos++] : -1; }
  int read(uint8_t *b, size_t n) override { size_t i = 0; for (; i < n && ready() > 0; i++) b[i] = rx[pos++]; return (int)i; }
  int peek() override { return ready() > 0 ? rx[pos] : -1; }
  int connect(IPAddress, uint16_t) override { return 1; }
  int connect(const char *, uint16_t) override { return 1; }
  size_t write(uint8_t) override { return 1; }
  size_t write(const uint8_t *, size_t n) override { return n; }
  void flush() override {}
  void stop() override { up = false; }
  uint8_t connected() override { return up; }
  operator bool() override { return up; }
};

struct Sink : Stream {                  // what PayloadSink does, without the PSRAM
  std::string d;
  size_t write(uint8_t b) override { d.push_back((char)b); return 1; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};

static std::vector<uint8_t> publish_packet(const std::string &topic, const std::string &payload, int claimed_topic_len = -1) {
  std::vector<uint8_t> v;
  v.push_back(0x30);
  uint32_t rem = 2 + topic.size() + payload.size();
  do { uint8_t d = rem % 128; rem /= 128; if (rem) d |= 128; v.push_back(d); } while (rem);
  int tl = claimed_topic_len >= 0 ? claimed_topic_len : (int)topic.size();
  v.push_back(tl >> 8); v.push_back(tl & 0xFF);
  v.insert(v.end(), topic.begin(), topic.end());
  v.insert(v.end(), payload.begin(), payload.end());
  return v;
}

struct Rig {
  FakeClient c;
  PubSubClient m{c};
  Sink sink;
  int calls = 0;
  std::string got;
  Rig() {
    m.setBufferSize(512); m.setKeepAlive(30); m.setSocketTimeout(TIMEOUT_S); m.setStream(sink);
    m.setCallback([this](char *, uint8_t *, unsigned int) { calls++; got = sink.d; sink.d.clear(); });
    c.feed({0x20, 0x02, 0x00, 0x00});                 // the broker's "connected"
    CHECK(m.connect("id", "bblp", "code"));
  }
  bool loop() { sink.d.clear(); c.watch.reset(); return m.loop(); }
};

static const std::string TOPIC = "device/TESTSERIAL0001/report";

int main() {
  {   // a report far larger than the library's buffer arrives whole in the sink
    Rig r;
    std::string big = "{\"print\":{\"pad\":\"" + std::string(60000, 'x') + "\"}}";
    r.c.feed(publish_packet(TOPIC, big));
    CHECK(r.loop());
    CHECK(r.calls == 1);
    CHECK(r.got == big);
    CHECK(!r.c.watch.timed_out(TIMEOUT_S * 1000));
  }
  {   // a broker that claims a topic longer than the packet: ignored, nothing written out of bounds
    Rig r;
    r.c.feed(publish_packet(TOPIC, std::string(2000, 'z'), 60000));
    CHECK(r.loop());
    CHECK(r.calls == 0);
  }
  {   // a packet that stops half way: the library reports success, the watch does not
    Rig r;
    std::vector<uint8_t> p = publish_packet(TOPIC, "{\"print\":{\"pad\":\"" + std::string(3000, 'y') + "\"}}");
    p.resize(p.size() - 1500);
    r.c.feed(p);
    uint32_t t0 = fake_ms;
    CHECK(r.loop());                                   // "fine", says the library
    CHECK(r.calls == 0);
    CHECK(fake_ms - t0 >= TIMEOUT_S * 1000);
    CHECK(r.c.watch.timed_out(TIMEOUT_S * 1000));
  }
  {   // a large report that takes longer than the timeout in all, but never pauses for long: fine
    Rig r;
    std::string big = "{\"print\":{\"pad\":\"" + std::string(20000, 'x') + "\"}}";
    r.c.feed(publish_packet(TOPIC, big), 200, 500);    // a 200 ms pause after every 500 bytes: about 8 s in all
    uint32_t t0 = fake_ms;
    CHECK(r.loop());
    CHECK(fake_ms - t0 > 2 * TIMEOUT_S * 1000);
    CHECK(r.calls == 1);
    CHECK(r.got == big);
    CHECK(!r.c.watch.timed_out(TIMEOUT_S * 1000));
  }
  {   // nothing to read at all: one look, no wait to speak of
    Rig r;
    CHECK(r.loop());
    CHECK(!r.c.watch.timed_out(TIMEOUT_S * 1000));
  }
  printf("%d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
