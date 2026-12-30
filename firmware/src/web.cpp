// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "web.h"
#include "web_page.h"
#include "settings.h"
#include "clock_core.h"
#include "ui.h"          // UI_BRIGHT_MAX
#include "net.h"
#include "fan.h"
#include "discovery.h"
#include "printer_link.h"
#include "web_auth.h"
#include "state_lock.h"
#include "update.h"
#include <lwip/sockets.h>
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

static WebServer server(80);
static FanReason fan_reason = FAN_REASON_IDLE;
static bool printer_changed = false;
static uint32_t restart_at = 0;

void web_set_fan_reason(FanReason r) { fan_reason = r; }
static bool fan_stalled = false;
void web_set_fan_stalled(bool stalled) { fan_stalled = stalled; }

bool web_take_printer_changed() {
  bool c = printer_changed;
  printer_changed = false;
  return c;
}

static void send_json(JsonDocument &doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send(code, "application/json", out);
}

static void send_ok() { server.send(200, "application/json", "{\"ok\":true}"); }
static void send_bad(const char *why) {
  JsonDocument d;
  d["ok"] = false;
  d["error"] = why;
  send_json(d, 400);
}

// Two checks on every request that changes something, both against other web pages open in the
// user's browser (which can reach this device because the browser is on the same network):
//  - the Host header must name this device, so a foreign domain pointed at its address is refused;
//  - a header only this device's own page sends must be present. Browsers do not let another site
//    add a custom header without asking the device first, and the device never says yes.
static bool host_ok() {
  String h = server.hostHeader();
  h.toLowerCase();
  int colon = h.indexOf(':');
  if (colon >= 0) h = h.substring(0, colon);
  if (h == HOST_NAME || h == HOST_NAME ".local") return true;
  if (net_connected() && h == net_ip()) return true;
  if (net_setup_ap() && h == WiFi.softAPIP().toString()) return true;
  return false;
}

// A request that came in through the setup network needs no login. That network has its own
// password, new at every start and shown only on the tower's screen, so whoever is on it has
// already stood in front of the tower. Both ends of the connection are checked: it must have
// arrived at the setup network's own address, from an address inside that network. (The first
// alone would not do: the chip also answers on that address for packets that arrive over the
// user's Wi-Fi.)
static bool via_setup_ap() {
  if (!net_setup_ap()) return false;
  WiFiClient c = server.client();
  IPAddress ap = WiFi.softAPIP(), here = c.localIP(), there = c.remoteIP();
  return here == ap && there[0] == ap[0] && there[1] == ap[1] && there[2] == ap[2] && !(there == ap);
}

static String token() { return server.header("X-FT-Token"); }

static bool logged_in() { return via_setup_ap() || auth.check(token().c_str(), millis()); }

static void send_login_needed() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(401, "application/json", "{\"ok\":false,\"error\":\"login\"}");
}

// For requests that only read.
static bool may_read() {
  if (!host_ok()) { server.send(403, "text/plain", "Forbidden"); return false; }
  if (!logged_in()) { send_login_needed(); return false; }
  return true;
}

// The two checks against other web pages, without the login: for the login request itself.
static bool same_page() {
  if (host_ok() && server.header("X-Requested-With") == "fumetower") return true;
  server.send(403, "application/json", "{\"ok\":false,\"error\":\"forbidden\"}");
  return false;
}

// For requests that change something.
static bool guard() {
  if (!same_page()) return false;
  if (!logged_in()) { send_login_needed(); return false; }
  return true;
}

// What anyone on the network may know: that this is a FumeTower, and whether they are logged in.
static void handle_hello() {
  StateLock hold;
  if (!host_ok()) return server.send(403, "text/plain", "Forbidden");
  JsonDocument d;
  d["name"] = FW_NAME;
  d["auth"] = logged_in();
  d["via_setup"] = via_setup_ap();
  d["locked_s"] = (auth.locked_ms(millis()) + 999) / 1000;
  send_json(d);
}

static void handle_login() {
  StateLock hold;
  if (!same_page()) return;
  char tok[AUTH_TOKEN_LEN + 1];
  AuthResult r = auth.login(server.arg("password").c_str(), millis(), tok);
  JsonDocument d;
  d["ok"] = r == AUTH_OK;
  if (r == AUTH_OK) d["token"] = tok;
  else d["error"] = r == AUTH_LOCKED ? "locked" : "password";
  d["locked_s"] = (auth.locked_ms(millis()) + 999) / 1000;
  send_json(d, r == AUTH_OK ? 200 : r == AUTH_LOCKED ? 429 : 401);
}

static void handle_logout() {
  StateLock hold;
  if (!same_page()) return;
  auth.logout(token().c_str());
  send_ok();
}

static void handle_password() {
  StateLock hold;
  if (!guard()) return;
  String tok = token();
  AuthResult r = auth.change(server.arg("current").c_str(), server.arg("new").c_str(), tok.c_str(), millis());
  JsonDocument d;
  d["ok"] = r == AUTH_OK;
  if (r != AUTH_OK) d["error"] = r == AUTH_LOCKED ? "locked" : r == AUTH_BAD_NEW ? "new" : "password";
  d["locked_s"] = (auth.locked_ms(millis()) + 999) / 1000;
  send_json(d, r == AUTH_OK ? 200 : r == AUTH_LOCKED ? 429 : r == AUTH_BAD_NEW ? 400 : 401);
}

const char *restart_reason();          // main.cpp
uint32_t memory_low_water();
static void handle_status() {
  StateLock hold;
  if (!may_read()) return;
  LinkStatus link;
  printer_link_status(&link);
  JsonDocument d;
  d["name"] = FW_NAME;
  d["version"] = FW_VERSION;
  d["uptime_s"] = millis() / 1000;
  d["started_after"] = restart_reason();
  d["memory_low"] = memory_low_water();

  JsonObject w = d["wifi"].to<JsonObject>();
  w["ssid"] = settings.wifi_ssid;
  w["connected"] = net_connected();
  w["ip"] = net_ip();
  w["rssi"] = net_connected() ? WiFi.RSSI() : 0;
  w["setup_ap"] = net_setup_ap();

  JsonObject p = d["printer"].to<JsonObject>();
  p["host"] = settings.printer_host;
  p["serial"] = settings.printer_serial;
  p["name"] = settings.printer_name;
  p["code_set"] = settings.access_code[0] != 0;      // the code itself never leaves the device
  p["verify_cert"] = settings.verify_cert;
  p["connected"] = link.connected;
  p["error"] = link_error_name(link.error);
  p["state"] = link.printer.gcode_state;
  p["printing"] = link.connected && link.printer.active;
  p["exhaust_pct"] = link.printer.exhaust_pct;
  p["exhaust_src"] = link.printer.exhaust_src;
  p["progress_pct"] = link.printer.progress_pct;
  p["remaining_min"] = link.printer.remaining_min;
  p["reports"] = link.reports;
  p["last_report_bytes"] = link.last_report_bytes;

  JsonObject f = d["fan"].to<JsonObject>();
  f["pct"] = fan_pct();
  f["rpm"] = fan_rpm();
  f["reason"] = fan_reason_name(fan_reason);
  f["manual"] = settings.manual;
  f["manual_pct"] = settings.manual_pct;
  f["base_pct"] = settings.base_pct;
  f["quiet_max_pct"] = settings.quiet_max_pct;
  f["purge_min"] = settings.purge_min;
  f["stalled"] = fan_stalled;
  f["stall_watch"] = settings.stall_watch;
  f["pwm_pin"] = settings.pwm_pin;            // both as saved; a change takes effect at the restart that follows it
  f["tach_pin"] = settings.tach_pin;

  JsonObject c = d["filter"].to<JsonObject>();
  c["run_minutes"] = usage_minutes();
  c["limit_hours"] = settings.limit_hours;

  JsonObject s = d["screen"].to<JsonObject>();
  s["brightness"] = settings.brightness;
  s["sleep_idle"] = settings.sleep_min > 0;      // the page still has a yes/no; the minutes are chosen on the screen
  s["sleep_min"] = settings.sleep_min;
  s["rest_mode"] = settings.rest_mode;
  s["time_zone"] = settings.time_zone;
  s["lang"] = settings.lang;

  UpdateStatus us;
  update_status(&us);
  JsonObject u = d["update"].to<JsonObject>();
  static const char *STAGE[] = {"none", "ask", "loading", "installed", "failed", "went_back"};
  u["stage"] = STAGE[us.stage];
  u["from_file"] = us.from_file;
  u["version"] = us.version;                  // what the stage is about
  u["pct"] = us.pct;
  u["why"] = update_why_name(us.why);
  u["newest"] = us.newest;                    // on GitHub, "" when not read yet
  u["newer"] = us.newer;
  u["looking"] = us.looking;
  u["look"] = update_why_name(us.look);
  u["on_trial"] = us.on_trial;
  u["daily"] = settings.update_look;
  u["board"] = update_board();

  JsonObject a = d["page"].to<JsonObject>();
  a["device_password"] = auth.record().shown[0] != 0;   // still the one the tower made (and shows on its screen)
  a["via_setup"] = via_setup_ap();
  send_json(d);
}

static void handle_printers() {
  StateLock hold;
  if (!may_read()) return;
  discovery_search();
  JsonDocument d;
  JsonArray a = d["printers"].to<JsonArray>();
  for (int i = 0; i < discovery_count(); i++) {
    const FoundPrinter *p = discovery_at(i);
    JsonObject o = a.add<JsonObject>();
    o["serial"] = p->serial;
    o["ip"] = p->ip;
    o["name"] = p->name;
    o["model"] = p->model;
    o["age_s"] = (millis() - p->seen_ms) / 1000;
  }
  send_json(d);
}

static bool arg_text(const char *name, char *dst, size_t n) {
  if (!server.hasArg(name)) return false;
  String v = server.arg(name);
  v.trim();
  if (v.length() >= n) return false;
  strcpy(dst, v.c_str());
  return true;
}

static bool arg_int(const char *name, int lo, int hi, int *out) {
  if (!server.hasArg(name)) return false;
  String v = server.arg(name);
  if (!v.length()) return false;
  *out = constrain((int)v.toInt(), lo, hi);
  return true;
}

// Only the fields a request carries are changed, and nothing is changed unless the whole request
// is valid: the work is done on a copy.
//
// A saved secret belongs to the place it was entered for. Nobody has to log in to use this page,
// so without that rule anyone on the network could point the tower at a machine of their own and
// have the saved access code (or the Wi-Fi password) sent there. So:
//  - a new printer address or serial number, or switching the certificate check off, needs the
//    access code in the same request; otherwise the saved code is forgotten;
//  - a new Wi-Fi name needs its password in the same request; otherwise the saved one is forgotten.
static void handle_settings() {
  StateLock hold;
  if (!guard()) return;
  Settings next = settings;
  bool wifi_changed = false, printer = false, target_changed = false;
  char buf[70];
  int n;

  if (server.hasArg("wifi_ssid")) {
    if (!arg_text("wifi_ssid", buf, sizeof next.wifi_ssid) || !buf[0]) return send_bad("wifi_ssid");
    bool new_name = strcmp(buf, next.wifi_ssid) != 0;
    bool has_pass = server.hasArg("wifi_pass") && server.arg("wifi_pass").length() > 0;
    if (has_pass && server.arg("wifi_pass").length() >= sizeof next.wifi_pass) return send_bad("wifi_pass");
    if (new_name) {
      strcpy(next.wifi_ssid, buf);
      next.wifi_pass[0] = 0;
      wifi_changed = true;
    }
    if (has_pass) {
      strcpy(next.wifi_pass, server.arg("wifi_pass").c_str());
      wifi_changed = true;
    } else if (server.hasArg("wifi_open") && next.wifi_pass[0]) {
      next.wifi_pass[0] = 0;                       // the network has no password (any more)
      wifi_changed = true;
    }
  }

  if (server.hasArg("printer_forget")) {
    next.printer_host[0] = next.printer_serial[0] = next.access_code[0] = next.printer_name[0] = 0;
    printer = true;
  } else {
    if (server.hasArg("printer_host")) {
      if (!arg_text("printer_host", buf, sizeof next.printer_host)) return send_bad("printer_host");
      IPAddress ip;
      if (buf[0] && !ip.fromString(buf)) return send_bad("printer_host");
      if (strcmp(buf, next.printer_host)) { strcpy(next.printer_host, buf); printer = target_changed = true; }
    }
    if (server.hasArg("printer_serial")) {
      if (!arg_text("printer_serial", buf, sizeof next.printer_serial)) return send_bad("printer_serial");
      for (char *c = buf; *c; c++) *c = toupper(*c);
      if (strcmp(buf, next.printer_serial)) { strcpy(next.printer_serial, buf); printer = target_changed = true; }
    }
    if (server.hasArg("verify_cert")) {
      bool v = server.arg("verify_cert") == "1";
      if (v != next.verify_cert) {
        if (!v) target_changed = true;             // from checked to unchecked
        next.verify_cert = v;
        printer = true;
      }
    }
    if (server.hasArg("access_code") && server.arg("access_code").length()) {
      if (!arg_text("access_code", buf, sizeof next.access_code)) return send_bad("access_code");
      if (strcmp(buf, next.access_code)) { strcpy(next.access_code, buf); printer = true; }
    } else if (target_changed) {
      next.access_code[0] = 0;
    }
    if (server.hasArg("printer_name")) {
      if (!arg_text("printer_name", buf, sizeof next.printer_name)) return send_bad("printer_name");
      strcpy(next.printer_name, buf);
    }
  }

  if (arg_int("base_pct", 0, 100, &n)) next.base_pct = n;
  if (arg_int("quiet_max_pct", 0, 100, &n)) next.quiet_max_pct = n;
  if (next.quiet_max_pct < next.base_pct) next.quiet_max_pct = next.base_pct;
  if (arg_int("purge_min", 0, 120, &n)) next.purge_min = n;
  if (server.hasArg("manual")) next.manual = server.arg("manual") == "1";
  if (arg_int("manual_pct", 0, 100, &n)) next.manual_pct = n;
  if (server.hasArg("stall_watch")) next.stall_watch = server.arg("stall_watch") == "1";
  bool tach_changed = false;   // either of the fan's two pins
  if (arg_int("pwm_pin", 0, 48, &n)) {
    if (!fan_pwm_pin_ok(n)) return send_bad("pwm_pin");
    tach_changed = n != next.pwm_pin;
    next.pwm_pin = n;
  }
  if (arg_int("tach_pin", -1, 48, &n)) {
    if (n != -1 && !fan_tach_pin_ok(n)) return send_bad("tach_pin");
    tach_changed = tach_changed || n != next.tach_pin;
    next.tach_pin = n;
  }
  if (!fan_pins_ok(next.pwm_pin, next.tach_pin)) return send_bad("fan_pins");   // both wires on one pin
  if (arg_int("limit_hours", 10, 500, &n)) next.limit_hours = n;   // the screen steps by 50 from 50; the page can set what the nose found
  if (arg_int("brightness", 1, UI_BRIGHT_MAX, &n)) next.brightness = n;
  if (server.hasArg("sleep_idle")) next.sleep_min = server.arg("sleep_idle") == "1" ? (next.sleep_min ? next.sleep_min : 5) : 0;
  if (arg_int("sleep_min", 0, 30, &n)) next.sleep_min = n;
  if (arg_int("rest_mode", 0, UI_REST_COUNT - 1, &n)) next.rest_mode = n;
  if (server.hasArg("time_zone")) {
    String z = server.arg("time_zone");
    if (z != "" && z != "-" && tz_find(z.c_str()) < 0) return send_bad("time_zone");
    strncpy(next.time_zone, z.c_str(), sizeof next.time_zone - 1);
    next.time_zone[sizeof next.time_zone - 1] = 0;
  }
  if (server.hasArg("update_look")) next.update_look = server.arg("update_look") == "1";
  if (arg_int("lang", 0, 1, &n)) next.lang = n;

  settings = next;
  settings_save();
  if (printer) printer_changed = true;
  JsonDocument d;
  d["ok"] = true;
  d["restart"] = wifi_changed || tach_changed;
  d["code_needed"] = settings.printer_host[0] && settings.printer_serial[0] && !settings.access_code[0];
  send_json(d);
  if (wifi_changed || tach_changed) restart_at = millis() + 1500;      // join the new network from a clean start
}

static void handle_filter_reset() {
  StateLock hold;
  if (!guard()) return;
  usage_reset();
  send_ok();
}

static void handle_restart() {
  StateLock hold;
  if (!guard()) return;
  send_ok();
  restart_at = millis() + 800;
}

static void handle_factory_reset() {
  StateLock hold;
  if (!guard()) return;
  if (server.arg("confirm") != "ERASE") return send_bad("confirm");
  settings_erase();
  send_ok();
  restart_at = millis() + 800;
}

// ---- new firmware (update.h). The tower's screen has the last word on both ways.
// Look at GitHub now; the page reads the outcome from the status.
static void handle_update_look() {
  StateLock hold;
  if (!guard()) return;
  if (!net_connected()) return send_bad("no_answer");
  if (!update_look()) return send_bad("busy");
  send_ok();
}

// Asked before a file is sent, because a refusal in the middle of a large request does not reach the page.
static void handle_update_ready() {
  StateLock hold;
  if (!guard()) return;
  long size = server.arg("size").toInt();
  UpdateWhy why = update_file_ready(size > 0 ? (size_t)size : 0);
  if (why != UPDATE_OK) return send_bad(update_why_name(why));
  send_ok();
}

// The file itself is the body of the request, as it is (no form around it). A handler class of its own instead of
// server.on(): that would also be called for a form with a file in it, where the library has no raw body to give.
class UpdateBody : public RequestHandler {
  bool ours_ = false;               // the request that is coming in now was let in
  UpdateWhy why_ = UPDATE_BAD_SIZE;

  static bool matches(HTTPMethod method, const String &uri) { return method == HTTP_POST && uri == "/api/update"; }
  void start() {
    ours_ = false;
    why_ = UPDATE_BAD_SIZE;
    {
      StateLock hold;
      ours_ = host_ok() && server.header("X-Requested-With") == "fumetower" && logged_in();
    }
    int size = server.clientContentLength();
    if (ours_) why_ = update_file_begin(size > 0 ? (size_t)size : 0);
    // Whoever may not send anything does not get to send megabytes either.
    if (!ours_ || why_ != UPDATE_OK) shutdown(server.client().fd(), SHUT_RD);
  }

 public:
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  bool canHandle(WebServer &, HTTPMethod method, const String &uri) override { return matches(method, uri); }
  bool canRaw(WebServer &, const String &uri) override { return uri == "/api/update"; }
  void raw(WebServer &, const String &, HTTPRaw &r) override { body(r); }
  bool handle(WebServer &, HTTPMethod method, const String &uri) override { return matches(method, uri) && answer(); }
#else
  bool canHandle(HTTPMethod method, String uri) override { return matches(method, uri); }
  bool canRaw(String uri) override { return uri == "/api/update"; }
  void raw(WebServer &, String, HTTPRaw &r) override { body(r); }
  bool handle(WebServer &, HTTPMethod method, String uri) override { return matches(method, uri) && answer(); }
#endif

 private:
  void body(HTTPRaw &r) {
    switch (r.status) {
      case RAW_START: start(); break;
      case RAW_WRITE: if (ours_ && why_ == UPDATE_OK) why_ = update_file_write(r.buf, r.currentSize); break;
      case RAW_END:   if (ours_ && why_ == UPDATE_OK) why_ = update_file_end(); break;
      case RAW_ABORTED:
        if (ours_ && why_ == UPDATE_OK) update_file_abort();
        ours_ = false;
        break;
    }
  }
  bool answer() {
    StateLock hold;
    bool was = ours_;
    ours_ = false;
    if (!was) { if (guard()) send_bad("size"); return true; }          // not a raw body, or an empty one
    if (why_ != UPDATE_OK) send_bad(update_why_name(why_)); else send_ok();
    return true;
  }
};

static void handle_not_found() {
  StateLock hold;
  // On the setup network every address leads to the page, which is what makes phones show it.
  if (net_setup_ap() && !host_ok()) {
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "Not found");
}

void web_begin() {
  server.on("/", HTTP_GET, []() {
    bool known;
    { StateLock hold; known = host_ok(); }           // not held while the page is sent: that can take as long as the client likes
    if (!known) return handle_not_found();           // asked for under another name: send the phone to the right one
    server.sendHeader("Cache-Control", "no-cache");
    // The page needs nothing from anywhere else, and no other page may frame it or post to it.
    server.sendHeader("Content-Security-Policy",
                      "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src data:; "
                      "base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
    server.sendHeader("X-Frame-Options", "DENY");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("Referrer-Policy", "no-referrer");
    // The page is the same until the firmware changes: a browser that has it is told so (304) and the 30 KB stay here.
    static const char PAGE_TAG[] = "\"" FW_VERSION "-" __DATE__ "-" __TIME__ "\"";
    server.sendHeader("ETag", PAGE_TAG);
    if (server.header("If-None-Match") == PAGE_TAG) { server.send(304, "text/html; charset=utf-8", ""); return; }
    server.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
  });
  server.on("/api/hello", HTTP_GET, handle_hello);
  server.on("/api/login", HTTP_POST, handle_login);
  server.on("/api/logout", HTTP_POST, handle_logout);
  server.on("/api/password", HTTP_POST, handle_password);
  server.on("/api/status", HTTP_GET, handle_status);
  server.on("/api/printers", HTTP_GET, handle_printers);
  server.on("/api/settings", HTTP_POST, handle_settings);
  server.on("/api/filter/reset", HTTP_POST, handle_filter_reset);
  server.on("/api/restart", HTTP_POST, handle_restart);
  server.on("/api/factory-reset", HTTP_POST, handle_factory_reset);
  server.on("/api/update/look", HTTP_POST, handle_update_look);
  server.on("/api/update/ready", HTTP_POST, handle_update_ready);
  server.addHandler(new UpdateBody());
  server.onNotFound(handle_not_found);
  static const char *wanted_headers[] = {"X-Requested-With", "X-FT-Token", "If-None-Match"};
  server.collectHeaders(wanted_headers, 3);
  server.begin();
  // Its own task: see state_lock.h. Same core and priority as the main loop.
  xTaskCreatePinnedToCore([](void *) { for (;;) { server.handleClient(); vTaskDelay(pdMS_TO_TICKS(2)); } },
                          "web", 10240, nullptr, 1, nullptr, 1);
}

// Called from the main loop, with the state lock held.
void web_loop() {
  web_auth_loop();
  if (restart_at && (int32_t)(millis() - restart_at) >= 0) {
    Serial.println("[Web] Restarting");
    update_keep();                              // someone used this page: a version on trial has shown that it works
    delay(100);
    ESP.restart();
  }
}
