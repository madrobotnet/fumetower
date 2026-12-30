// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "net.h"
#include "settings.h"
#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <esp_wifi.h>
#include "auth_core.h"
#include "web_auth.h"

static DNSServer dns;
static bool ap_up = false;
static bool mdns_up = false;
static uint32_t connected_since = 0;       // 0: not connected
static uint32_t down_since = 0;            // when the saved network was last seen to be out of reach
static uint32_t last_rejoin_ms = 0;
static char ip_text[16] = "";
static char ap_pass[16] = "";

static const uint32_t AP_AFTER_DOWN_MS = 5UL * 60000;   // saved network out of reach this long: open the setup network too
static const uint32_t AP_CLOSE_AFTER_MS = 60000;         // joined again for this long: close it
static const uint32_t REJOIN_EVERY_MS = 45000;           // see net_loop()
static const uint32_t JOIN_GIVE_UP_MS = 20000;           // a join asked for on the screen
static const uint32_t SCAN_GIVE_UP_MS = 20000;
static const int SCAN_PASSES = 3;

static NetFound found[NET_FOUND_MAX];
static int found_n = 0;
static bool scanning = false;        // a search was asked for and has not ended
static bool scan_running = false;    // the radio has accepted it
static uint32_t scan_started = 0, scan_kick_at = 0;
static int scan_tries = 0;
// Set by the Wi-Fi library's task when the radio reports a search as over.
static volatile bool scan_over = false;
static volatile uint32_t scan_status = 0, scan_number = 0;
static NetJoin join_state = NET_JOIN_IDLE;
static char join_ssid[33], join_pass[65];
static uint32_t join_started = 0;
// Set from the Wi-Fi library's own task while a join is being tried: why the access point let go of us.
static volatile bool saw_refused = false, saw_absent = false;
static NetWhy join_why = NET_WHY_UNKNOWN;

// Twelve random characters in three groups, "k7m2-pq9x-t4hw". Eight would be too few here: someone
// in radio range who records a phone joining can try passwords on their own machine as fast as it
// goes, and what was typed over that connection (the home Wi-Fi password, the printer's access
// code) is readable to whoever finds the password. Twelve from 31 symbols puts that out of reach.
// Called only after WiFi.mode(): the chip's random source is truly random only while the radio is on.
static void make_ap_password() {
  char raw[13];
  auth_random_chars(web_auth_random, raw, 12);
  snprintf(ap_pass, sizeof ap_pass, "%.4s-%.4s-%.4s", raw, raw + 4, raw + 8);
}

static void ap_start() {
  if (ap_up) return;
  WiFi.mode(settings.wifi_ssid[0] ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(SETUP_AP_NAME, ap_pass);     // WPA2; the password is on the screen, not in the log
  // Every name resolves to this device, so phones open the settings page by themselves.
  dns.start(53, "*", WiFi.softAPIP());
  ap_up = true;
  Serial.printf("[Net] Setup network \"%s\" is up, page at http://%s\n", SETUP_AP_NAME, WiFi.softAPIP().toString().c_str());
#ifdef FAN_DUMMY
  // Only a bench build prints this: on a board whose screen does not work yet there is no other way in.
  Serial.printf("[Diag] its password: %s\n", ap_pass);
#endif
}

static void ap_stop() {
  if (!ap_up) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  ap_up = false;
  Serial.println("[Net] Setup network closed");
}

void net_begin() {
  WiFi.persistent(false);              // the settings module is the only place credentials are stored
  WiFi.setHostname(HOST_NAME);
  WiFi.setAutoReconnect(true);
  // No modem sleep: with it the radio dozes between beacons and every answer of the web page and every report of the
  // printer waits for the next one (up to about 0.1 s each). The board is on mains power.
  WiFi.setSleep(false);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    scan_status = info.wifi_scan_done.status;
    scan_number = info.wifi_scan_done.number;
    scan_over = true;
  }, ARDUINO_EVENT_WIFI_SCAN_DONE);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    if (join_state != NET_JOIN_TRYING) return;
    switch (info.wifi_sta_disconnected.reason) {
      case WIFI_REASON_AUTH_EXPIRE: case WIFI_REASON_MIC_FAILURE: case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
      case WIFI_REASON_AUTH_FAIL: case WIFI_REASON_HANDSHAKE_TIMEOUT: saw_refused = true; break;
      case WIFI_REASON_NO_AP_FOUND: saw_absent = true; break;
      default: break;
    }
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(settings.wifi_ssid[0] ? WIFI_STA : WIFI_AP);
  make_ap_password();
  down_since = last_rejoin_ms = millis();
  if (settings.wifi_ssid[0]) {
    WiFi.begin(settings.wifi_ssid, settings.wifi_pass);
    Serial.printf("[Net] Joining \"%s\"\n", settings.wifi_ssid);
  } else {
    ap_start();
  }
}

// The radio must be a station to search or join, also while it is only the setup network.
// True when the station side was switched on just now: it needs a moment before it takes a search.
static bool station_on() {
  if (WiFi.getMode() != WIFI_AP) return false;
  WiFi.mode(WIFI_AP_STA);
  return true;
}

// Searching, as the first board tests (2026-12-17) taught it:
//  - it is started from net_loop(), not in the same breath as the station side is switched on;
//  - the radio is asked directly, with every field of the request set. The library's own scanNetworks() leaves one
//    field of that request as it finds it on the stack, and it treats "not running" as "failed" between its own steps;
//    a build that listed networks stopped doing so after nothing but the compiler's optimisation level had changed;
//  - the radio's own report says how a search ended; an empty or broken-off one is tried again, up to three times.
void net_scan() {
  if (scanning || join_state == NET_JOIN_TRYING) return;
  bool fresh = station_on();
  // A station that keeps trying to reach a saved network that is not there makes every search fail, so it is told
  // to stop; net_loop() asks for the saved network again when the search is over.
  if (settings.wifi_ssid[0] && WiFi.status() != WL_CONNECTED) WiFi.disconnect(false);
  scanning = true;
  scan_running = false;
  scan_tries = 0;
  found_n = 0;
  scan_started = millis();
  scan_kick_at = scan_started + (fresh ? 600 : 0);
  Serial.println("[Net] Search for networks asked for");
}

bool net_scanning() { return scanning; }
int net_found(const NetFound **list) { *list = found; return found_n; }
NetJoin net_join_state() { return join_state; }
NetWhy net_join_why() { return join_why; }

// One network heard goes into the list: one name with several access points counts once, by its strongest; a hidden
// network has no name to show; when the list is full the weakest gives way.
static void scan_take(const char *name, int rssi, bool secured) {
  size_t len = strlen(name);
  if (!len || len >= sizeof found[0].ssid) return;
  int at = -1;
  for (int k = 0; k < found_n; k++) if (!strcmp(name, found[k].ssid)) at = k;
  if (at >= 0) { if (rssi > found[at].rssi) found[at].rssi = rssi; return; }
  if (found_n == NET_FOUND_MAX) {
    at = 0;
    for (int k = 1; k < found_n; k++) if (found[k].rssi < found[at].rssi) at = k;
    if (rssi <= found[at].rssi) return;
  } else at = found_n++;
  strcpy(found[at].ssid, name);
  found[at].rssi = rssi < -127 ? -127 : rssi;
  found[at].secured = secured;
}
static void scan_sort() {                                                      // strongest first
  for (int a = 0; a < found_n; a++)
    for (int b = a + 1; b < found_n; b++)
      if (found[b].rssi > found[a].rssi) { NetFound t = found[a]; found[a] = found[b]; found[b] = t; }
}
// The list is read from the radio itself. The library's copy was not there on Arduino core 3 (it answered "no search"
// although the radio had counted networks), and which of the two reads first is not ours to decide: so the radio is
// asked first and the library's copy is the fallback.
static int scan_collect() {
  uint16_t n = 0;
  if (esp_wifi_scan_get_ap_num(&n) == ESP_OK && n) {
    if (n > 24) n = 24;
    wifi_ap_record_t *recs = (wifi_ap_record_t *)calloc(n, sizeof(wifi_ap_record_t));
    if (recs && esp_wifi_scan_get_ap_records(&n, recs) == ESP_OK)
      for (int i = 0; i < n; i++) scan_take((const char *)recs[i].ssid, recs[i].rssi, recs[i].authmode != WIFI_AUTH_OPEN);
    free(recs);
  }
  if (!found_n) {
    int m = WiFi.scanComplete();
    for (int i = 0; i < m; i++) scan_take(WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
  }
  scan_sort();
  WiFi.scanDelete();
  return found_n;
}

void net_join(const char *ssid, const char *pass) {
  if (!ssid || !ssid[0] || strlen(ssid) >= sizeof join_ssid || strlen(pass) >= sizeof join_pass) return;
  strcpy(join_ssid, ssid);
  strcpy(join_pass, pass);
  if (scanning) { WiFi.scanDelete(); scanning = false; }
  station_on();
  WiFi.disconnect(false);
  WiFi.begin(join_ssid, join_pass[0] ? join_pass : NULL);
  saw_refused = saw_absent = false;
  join_why = NET_WHY_UNKNOWN;
  join_state = NET_JOIN_TRYING;
  join_started = millis();
  connected_since = 0;
  ip_text[0] = 0;
  Serial.printf("[Net] Trying \"%s\" (asked for on the screen)\n", join_ssid);      // the name only, never the password
}

void net_loop() {
  uint32_t now = millis();
  if (scanning) {
    if (!scan_running) {
      if ((int32_t)(now - scan_kick_at) >= 0) {
        WiFi.enableSTA(true);
        WiFi.scanDelete();
        wifi_scan_config_t ask = {};              // every field: all channels, any name, hidden ones left out
        ask.scan_type = WIFI_SCAN_TYPE_ACTIVE;
        ask.scan_time.active.min = 100;
        ask.scan_time.active.max = 300;
        scan_over = false;
        esp_err_t e = esp_wifi_scan_start(&ask, false);
        scan_tries++;
        Serial.printf("[Net] Search %d started: %s (mode %d, %d on the setup network)\n", scan_tries, esp_err_to_name(e), (int)WiFi.getMode(), (int)WiFi.softAPgetStationNum());
        if (e == ESP_OK) scan_running = true; else scan_kick_at = now + 500;
      }
    } else if (scan_over) {
      scan_over = false;
      int lib = WiFi.scanComplete();
      int n = scan_status == 0 ? scan_collect() : 0;
      Serial.printf("[Net] Search %d over: status %u, the radio counted %u, the library held %d, listed %d\n", scan_tries, (unsigned)scan_status, (unsigned)scan_number, lib, n);
      scan_running = false;
      // One pass heard two or three of the five or six networks in reach (board test, 2026-12-17), a different few
      // each time: so there are always three passes and what they heard is put together.
      if (scan_tries < SCAN_PASSES) scan_kick_at = now + 100;
      else scanning = false;
    }
    if (scanning && (uint32_t)(now - scan_started) > SCAN_GIVE_UP_MS) { scanning = false; Serial.println("[Net] Search given up: no result in time"); }
    if (!scanning) {
      last_rejoin_ms = now - REJOIN_EVERY_MS;      // back to the saved network at once, if there is one and it is not joined
      down_since = now;
    } else {
      if (ap_up) dns.processNextRequest();
      if (WiFi.status() != WL_CONNECTED) return;   // nothing below may call WiFi.begin() while the search runs
    }
  }
  if (join_state == NET_JOIN_TRYING) {
    bool joined = WiFi.status() == WL_CONNECTED && (uint32_t)(now - join_started) > 500 && WiFi.SSID() == join_ssid;
    if (joined) {
      // It worked: only now does it become the saved network.
      strcpy(settings.wifi_ssid, join_ssid);
      strcpy(settings.wifi_pass, join_pass);
      settings_save();
      join_state = NET_JOIN_OK;
      Serial.println("[Net] Joined; saved as the network to use");
    } else if ((uint32_t)(now - join_started) > JOIN_GIVE_UP_MS) {
      join_state = NET_JOIN_FAILED;
      // A wrong password shows as a handshake that never finishes or as a refusal; a weak signal can look the same.
      join_why = saw_refused ? NET_WHY_PASSWORD : saw_absent ? NET_WHY_NOT_FOUND : NET_WHY_UNKNOWN;
      WiFi.disconnect(false);
      if (settings.wifi_ssid[0]) WiFi.begin(settings.wifi_ssid, settings.wifi_pass);    // back to the one that was saved
      down_since = last_rejoin_ms = now;
      Serial.println("[Net] That network did not let us in");
    } else {
      if (ap_up) dns.processNextRequest();
      return;
    }
    memset(join_pass, 0, sizeof join_pass);
  }
  bool up = WiFi.status() == WL_CONNECTED;
  if (up) {
    if (!connected_since) {
      connected_since = now ? now : 1;
      strncpy(ip_text, WiFi.localIP().toString().c_str(), sizeof ip_text - 1);
      Serial.printf("[Net] Joined, address %s\n", ip_text);
      if (!mdns_up && MDNS.begin(HOST_NAME)) {
        MDNS.addService("http", "tcp", 80);
        mdns_up = true;
      }
    }
    if (ap_up && (uint32_t)(now - connected_since) > AP_CLOSE_AFTER_MS) ap_stop();
  } else if (settings.wifi_ssid[0]) {
    if (connected_since) {             // just lost it
      connected_since = 0;
      ip_text[0] = 0;
      down_since = last_rejoin_ms = now;
    }
    // The Wi-Fi library retries by itself only after some kinds of disconnect; after others (a
    // failed handshake while the router restarts, for one) it gives up for good. So ask again.
    if ((uint32_t)(now - last_rejoin_ms) > REJOIN_EVERY_MS) {
      last_rejoin_ms = now;
      WiFi.disconnect(false);
      WiFi.begin(settings.wifi_ssid, settings.wifi_pass);
    }
    // A short dropout must not put a second network on the air: only after minutes without the saved one.
    if (!ap_up && (uint32_t)(now - down_since) > AP_AFTER_DOWN_MS) ap_start();
  }
  if (ap_up) dns.processNextRequest();
}

bool net_connected() { return WiFi.status() == WL_CONNECTED; }
bool net_setup_ap() { return ap_up; }
const char *net_ap_password() { return ap_pass; }
const char *net_ip() { return ip_text; }
