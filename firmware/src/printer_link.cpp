// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "printer_link.h"
#include "bambu_ca.h"
#include "wait_watch.h"
#include "alive.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <esp_heap_caps.h>

static const uint16_t MQTT_PORT = 8883;
static const uint32_t ASK_AGAIN_AFTER_MS = 90000;   // no report this long: ask for the full status again
static const uint32_t SILENT_AFTER_MS = 150000;     // still nothing: reconnect. (The MQTT keep-alive catches a dead link sooner.)
static const uint16_t SOCKET_TIMEOUT_S = 3;
static const uint32_t RETRY_MIN_MS = 5000;
static const uint32_t RETRY_MAX_MS = 60000;
static const uint32_t RETRY_BAD_CODE_MS = 60000;    // do not hammer a printer with a wrong access code
static const size_t SINK_BYTES = 256 * 1024;        // a full report is tens of kilobytes; this is headroom

// The MQTT library copies an incoming message into a small buffer and, when given a Stream, also
// writes every payload byte to it. This Stream keeps the whole payload in PSRAM, so a report of
// any realistic size can be parsed.
class PayloadSink : public Stream {
 public:
  bool begin() {
    if (buf_) return true;
    buf_ = (char *)heap_caps_malloc(SINK_BYTES, MALLOC_CAP_SPIRAM);
    cap_ = SINK_BYTES;
    if (!buf_) {                                   // no PSRAM: a smaller buffer still fits most reports' changes
      cap_ = 16 * 1024;
      buf_ = (char *)malloc(cap_);
    }
    if (!buf_) cap_ = 0;
    return buf_ != nullptr;
  }
  size_t write(uint8_t b) override {
    if (len_ < cap_) buf_[len_++] = (char)b; else overflow_ = true;
    return 1;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  void clear() { len_ = 0; overflow_ = false; }
  const char *data() const { return buf_; }
  size_t size() const { return len_; }
  bool overflowed() const { return overflow_; }

 private:
  char *buf_ = nullptr;
  size_t cap_ = 0, len_ = 0;
  bool overflow_ = false;
};

// The MQTT library waits for bytes in tight loops that never sleep. On this task that would keep
// the idle task of its core from running, and the watchdog restarts the chip after five seconds
// of that. Sleeping one tick whenever there is nothing to read turns those loops into real waits.
//
// It also keeps a WaitWatch (wait_watch.h), which is how the link task learns that the library
// gave up on a packet half way.
class PatientTls : public WiFiClientSecure {
 public:
  int available() override {
    int n = WiFiClientSecure::available();
    watch.note(n > 0, millis());
    if (n <= 0) vTaskDelay(1);
    return n;
  }
  // A long packet with every byte ready never waits above. Resting a tick every so many bytes
  // keeps the watchdog fed however much arrives, from a printer or from something posing as one.
  int read() override {
    int c = WiFiClientSecure::read();
    if (c >= 0 && ++since_rest_ >= 2048) { since_rest_ = 0; vTaskDelay(1); }
    return c;
  }
  using WiFiClientSecure::read;
  WaitWatch watch;

 private:
  uint32_t since_rest_ = 0;
};

struct LinkConfig {
  char host[40];
  char serial[24];
  char code[16];
  bool verify;
  uint32_t generation;      // goes up with every change, so the task notices
};

static SemaphoreHandle_t lock;
static LinkConfig wanted;                 // guarded by lock
static LinkStatus shared;                 // guarded by lock

static PatientTls tls;
static PubSubClient mqtt(tls);
static PayloadSink sink;
static JsonDocument filter;
static PrinterState state;                // owned by the link task
static char report_topic[48];
static uint32_t last_report_ms = 0;
static bool asked_again = false;
static char request_topic[48];
static uint32_t reports = 0, last_bytes = 0;
static uint32_t current_generation = 0;   // the configuration the link task is working with

static void publish_status(bool connected, LinkError err, bool configured) {
  xSemaphoreTake(lock, portMAX_DELAY);
  shared.configured = configured;
  shared.connected = connected;
  shared.error = err;
  shared.printer = state;
  shared.reports = reports;
  shared.last_report_bytes = last_bytes;
  shared.generation = current_generation;
  xSemaphoreGive(lock);
}

static void on_message(char *topic, uint8_t *, unsigned int) {
  // The payload is in the sink (complete), not in the library's small buffer.
  if (!strcmp(topic, report_topic) && !sink.overflowed() && sink.size() > 0) {
    JsonDocument doc;
    DeserializationError e = deserializeJson(doc, sink.data(), sink.size(), DeserializationOption::Filter(filter),
                                             DeserializationOption::NestingLimit(24));
    if (!e) {
      printer_state_merge(doc, state);
      last_report_ms = millis();
      asked_again = false;
      reports++;
      last_bytes = sink.size();
    }
  }
  sink.clear();
}

static const char PUSHALL[] = "{\"pushing\":{\"sequence_id\":\"0\",\"command\":\"pushall\"}}";

// One connection attempt. Returns LINK_OK when subscribed and the full status was requested.
// After a failed check: connect once more without checking, only to say in the log what the device showed.
// Nothing is sent over that connection, and the serial number itself is not printed (logs get pasted).
static void describe_certificate(IPAddress ip, const char *serial) {
  static uint32_t last = 0;
  if (last && (uint32_t)(millis() - last) < 60000) return;      // once a minute is plenty
  last = millis() ? millis() : 1;
  tls.setInsecure();
  if (tls.connect(ip, MQTT_PORT)) {
    const mbedtls_x509_crt *c = tls.getPeerCertificate();
    char dn[192];
    int depth = 0;
    for (const mbedtls_x509_crt *p = c; p; p = p->next) depth++;
    if (c) {
      mbedtls_x509_dn_gets(dn, sizeof dn, &c->subject);
      Serial.printf("[Printer] The device's certificate: named after the saved serial number: %s; certificates sent: %d\n", strstr(dn, serial) ? "yes" : "NO", depth);
      mbedtls_x509_dn_gets(dn, sizeof dn, &c->issuer);
      Serial.printf("[Printer]   issued by: %s\n", dn);
      if (c->next) { mbedtls_x509_dn_gets(dn, sizeof dn, &c->next->issuer); Serial.printf("[Printer]   whose own issuer is: %s\n", dn); }
    } else Serial.println("[Printer] The device showed no certificate");
  } else Serial.println("[Printer] Unchecked connection for a look at the certificate failed too");
  tls.stop();
}

static LinkError attempt(const LinkConfig &cfg) {
  IPAddress ip;
  if (!ip.fromString(cfg.host)) return LINK_ERR_UNREACHABLE;
  mqtt.disconnect();
  tls.stop();
  sink.clear();
  tls.setTimeout(8);                 // seconds to reach the address
  tls.setHandshakeTimeout(10);
  int ok;
  if (cfg.verify) {
    // The certificate must chain to Bambu Lab's authorities and be issued to this serial number.
    // The address is not part of the check: printers get theirs from the router.
    // setCACert() also switches the client back from "insecure" if the check was off before:
    // without it a client that once ran unchecked would keep skipping the check.
    tls.setCACert(BAMBU_CA_PEM);
    ok = tls.connect(ip, MQTT_PORT, cfg.serial, BAMBU_CA_PEM, nullptr, nullptr);
  } else {
    tls.setInsecure();
    ok = tls.connect(ip, MQTT_PORT);
  }
  if (!ok) {
    char why[96] = "";
    tls.lastError(why, sizeof why);
    Serial.printf("[Printer] TLS connection failed: %s\n", why[0] ? why : "no answer");
    bool cert = strstr(why, "X509") || strstr(why, "ertificate");
    tls.stop();
    if (cfg.verify && cert) describe_certificate(ip, cfg.serial);
    return cert ? LINK_ERR_CERTIFICATE : LINK_ERR_UNREACHABLE;
  }
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char client_id[32];
  snprintf(client_id, sizeof client_id, "fumetower-%02x%02x%02x", mac[3], mac[4], mac[5]);
  mqtt.setServer(ip, MQTT_PORT);
  if (!mqtt.connect(client_id, "bblp", cfg.code)) {
    int st = mqtt.state();
    Serial.printf("[Printer] MQTT refused (state %d)\n", st);
    tls.stop();
    return (st == MQTT_CONNECT_BAD_CREDENTIALS || st == MQTT_CONNECT_UNAUTHORIZED) ? LINK_ERR_ACCESS_CODE : LINK_ERR_MQTT;
  }
  snprintf(report_topic, sizeof report_topic, "device/%s/report", cfg.serial);
  snprintf(request_topic, sizeof request_topic, "device/%s/request", cfg.serial);
  if (!mqtt.subscribe(report_topic)) return LINK_ERR_MQTT;
  // Ask once for the whole status; after that the printer sends only what changes.
  mqtt.publish(request_topic, PUSHALL);
  last_report_ms = millis();
  asked_again = false;
  // Start from nothing: what was known before the connection dropped may no longer be true, and
  // the full report asked for above is on its way.
  printer_state_reset(state);
  Serial.println("[Printer] Connected");
  return LINK_OK;
}

static void link_task(void *) {
  static LinkConfig cfg;                           // not on the stack: a crash writes the stacks to flash, and this holds the access code
  memset(&cfg, 0, sizeof cfg);
  uint32_t seen_generation = 0;
  uint32_t next_try_ms = 0, retry_ms = RETRY_MIN_MS;
  LinkError err = LINK_ERR_NONE_YET;
  bool up = false;

  for (;;) {
    alive_beat(ALIVE_PRINTER);
    xSemaphoreTake(lock, portMAX_DELAY);
    bool changed = wanted.generation != seen_generation;
    if (changed) { cfg = wanted; seen_generation = wanted.generation; current_generation = seen_generation; }
    xSemaphoreGive(lock);
    bool configured = cfg.host[0] && cfg.serial[0] && cfg.code[0];
    uint32_t now = millis();

    if (changed) {
      mqtt.disconnect();
      tls.stop();
      up = false;
      printer_state_reset(state);
      err = LINK_ERR_NONE_YET;
      next_try_ms = now;
      retry_ms = RETRY_MIN_MS;
    }
    if (!configured || WiFi.status() != WL_CONNECTED) {
      if (up) { mqtt.disconnect(); tls.stop(); up = false; }
      publish_status(false, configured ? LINK_ERR_UNREACHABLE : LINK_ERR_NONE_YET, configured);
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }

    if (!up) {
      if ((int32_t)(now - next_try_ms) >= 0) {
        err = attempt(cfg);
        up = err == LINK_OK;
        if (up) {
          retry_ms = RETRY_MIN_MS;
        } else {
          uint32_t wait = err == LINK_ERR_ACCESS_CODE ? RETRY_BAD_CODE_MS : retry_ms;
          next_try_ms = millis() + wait;
          retry_ms = retry_ms * 2 > RETRY_MAX_MS ? RETRY_MAX_MS : retry_ms * 2;
        }
      }
      publish_status(false, up ? LINK_OK : err, true);
      vTaskDelay(pdMS_TO_TICKS(up ? 10 : 200));
      continue;
    }

    sink.clear();                                    // whatever a cut-off packet left behind must not lead the next one
    tls.watch.reset();
    bool alive = mqtt.loop();
    if (!alive) {                                    // the connection dropped (or the keep-alive ping went unanswered)
      Serial.printf("[Printer] Connection lost (state %d)\n", mqtt.state());
      up = false; err = LINK_ERR_UNREACHABLE; next_try_ms = millis() + RETRY_MIN_MS;
      tls.stop();
    } else if (tls.watch.timed_out(SOCKET_TIMEOUT_S * 1000UL)) {
      // A packet stopped arriving half way. The stream is out of step from here on, so start over.
      Serial.println("[Printer] A report was cut off, reconnecting");
      up = false; err = LINK_ERR_UNREACHABLE; next_try_ms = millis() + RETRY_MIN_MS;
      mqtt.disconnect(); tls.stop();
    } else if ((uint32_t)(millis() - last_report_ms) > SILENT_AFTER_MS) {
      Serial.println("[Printer] No report for a long time, reconnecting");
      up = false; err = LINK_ERR_SILENT; next_try_ms = millis() + RETRY_MIN_MS;
      mqtt.disconnect(); tls.stop();
    } else if (!asked_again && (uint32_t)(millis() - last_report_ms) > ASK_AGAIN_AFTER_MS) {
      // An idle printer may simply have nothing new to say. Ask before assuming the worst.
      asked_again = true;
      mqtt.publish(request_topic, PUSHALL);
    }
    // "Connected" for the rest of the firmware means reports are arriving.
    publish_status(up && state.seen, up ? LINK_OK : err, true);
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void printer_link_begin() {
  lock = xSemaphoreCreateMutex();
  if (!lock) Serial.println("[Printer] No memory for the lock");
  memset(&wanted, 0, sizeof wanted);
  memset(&shared, 0, sizeof shared);
  printer_state_reset(state);
  shared.printer = state;
  shared.error = LINK_ERR_NONE_YET;
  filter = printer_state_filter();
  sink.begin();
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(SOCKET_TIMEOUT_S);
  mqtt.setStream(sink);
  mqtt.setCallback(on_message);
  // TLS needs a deep stack; core 0 leaves core 1 to the screen.
  xTaskCreatePinnedToCore(link_task, "printer", 12288, nullptr, 1, nullptr, 0);
}

uint32_t printer_link_configure(const char *host, const char *serial, const char *access_code, bool verify_cert) {
  xSemaphoreTake(lock, portMAX_DELAY);
  strncpy(wanted.host, host ? host : "", sizeof wanted.host - 1);
  strncpy(wanted.serial, serial ? serial : "", sizeof wanted.serial - 1);
  strncpy(wanted.code, access_code ? access_code : "", sizeof wanted.code - 1);
  wanted.verify = verify_cert;
  uint32_t g = ++wanted.generation;
  xSemaphoreGive(lock);
  return g;
}

void printer_link_status(LinkStatus *out) {
  xSemaphoreTake(lock, portMAX_DELAY);
  *out = shared;
  xSemaphoreGive(lock);
}

const char *link_error_name(LinkError e) {
  switch (e) {
    case LINK_OK:              return "ok";
    case LINK_ERR_UNREACHABLE: return "unreachable";
    case LINK_ERR_CERTIFICATE: return "certificate";
    case LINK_ERR_ACCESS_CODE: return "access_code";
    case LINK_ERR_MQTT:        return "mqtt";
    case LINK_ERR_SILENT:      return "silent";
    default:                   return "not_tried";
  }
}
