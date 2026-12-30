# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""A stand-in for the tower, to look at the web page without a board.
It serves the page out of src/web_page.h and answers the API from made-up state.

    python3 tools/fake_device.py [port] [scene]      scenes: printing (default), idle, stalled, due, offline,
    newer: a version is out and the tower's screen asks about it; went_back: the last update did not work out
Then open http://localhost:8765/ . Nothing here talks to a printer; saved values live until the script stops."""
import json, re, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PAGE = re.search(r'R"HTML\((.*)\)HTML"', (ROOT / "src/web_page.h").read_text(encoding="utf-8"), re.S).group(1)
VERSION = re.findall(r'FW_VERSION\s+"([^"]+)"', (ROOT / "src/settings.h").read_text(encoding="utf-8"))[-1]   # the first is the bench build's

def scene(name):
    s = {"name": "FumeTower", "version": VERSION, "uptime_s": 4321,
         "wifi": {"ssid": "home", "connected": True, "ip": "192.0.2.10", "rssi": -58, "setup_ap": False},
         "printer": {"host": "192.0.2.20", "serial": "TESTSERIAL0001", "name": "X2D", "code_set": True, "verify_cert": True,
                     "connected": True, "error": "ok", "state": "RUNNING", "printing": True, "exhaust_pct": 60,
                     "exhaust_src": "airduct", "progress_pct": 43, "remaining_min": 72, "reports": 812, "last_report_bytes": 10493},
         "fan": {"pct": 42, "rpm": 1510, "reason": "tracking", "manual": False, "manual_pct": 50, "base_pct": 30,
                 "quiet_max_pct": 50, "purge_min": 10, "stalled": False, "stall_watch": True, "pwm_pin": 17, "tach_pin": 18},
         "filter": {"run_minutes": 42 * 60 + 10, "limit_hours": 200},
         "screen": {"brightness": 2, "sleep_idle": True, "sleep_min": 5, "rest_mode": 0, "time_zone": "Asia/Seoul", "lang": "ko"},
         "update": {"stage": "none", "from_file": False, "version": "", "pct": 0, "why": "ok", "newest": VERSION, "newer": False,
                    "looking": False, "look": "ok", "on_trial": False, "daily": True, "board": "jc8048w550"},
         "page": {"device_password": False, "via_setup": False}}
    p, f = s["printer"], s["fan"]
    if name in ("idle", "due", "newer", "went_back"):
        p.update(state="IDLE", printing=False, exhaust_pct=0, progress_pct=-1, remaining_min=-1); f.update(pct=0, rpm=0, reason="idle")
    if name == "due":
        s["filter"]["run_minutes"] = 203 * 60
    if name == "stalled":
        f.update(rpm=0, stalled=True)
    if name == "newer":
        s["update"].update(stage="ask", version="9.9.9", newest="9.9.9", newer=True)
    if name == "went_back":
        s["update"].update(stage="went_back", version="9.9.9", newest="9.9.9", newer=True)
    if name == "offline":
        p.update(connected=False, error="unreachable", state="", printing=False, exhaust_pct=-1, progress_pct=-1, remaining_min=-1)
        f.update(pct=0, rpm=0, reason="idle")
    return s

STATE = scene(sys.argv[2] if len(sys.argv) > 2 else "printing")

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def out(self, body, kind="application/json"):
        data = body.encode("utf-8") if isinstance(body, str) else json.dumps(body).encode("utf-8")
        self.send_response(200); self.send_header("Content-Type", kind + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def do_GET(self):
        if self.path == "/": return self.out(PAGE, "text/html")
        if self.path == "/api/hello": return self.out({"name": "FumeTower", "auth": True, "via_setup": False, "locked_s": 0})
        if self.path == "/api/status": return self.out(STATE)
        if self.path == "/api/printers":
            return self.out({"printers": [{"name": "X2D", "model": "X2D", "ip": "192.0.2.20", "serial": "TESTSERIAL0001"}]})
        self.send_error(404)
    def do_POST(self):
        u = STATE["update"]
        if self.path == "/api/update":                    # the file as it is, not a form
            body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
            ok = self.headers.get("X-Requested-With") == "fumetower" and b"other" not in body[80:112]
            if ok: u.update(stage="ask", from_file=True, version=body[48:80].rstrip(b"\0").decode())
            STATE["received"] = len(body)
            return self.out({"ok": True} if ok else {"ok": False, "error": "other_board"})
        form = {k: v[0] for k, v in parse_qs(self.rfile.read(int(self.headers.get("Content-Length") or 0)).decode()).items()}
        if self.path == "/api/settings":
            f = STATE["fan"]
            for k in ("manual_pct", "base_pct", "quiet_max_pct", "purge_min", "pwm_pin", "tach_pin"):
                if k in form: f[k] = int(form[k])
            for k in ("manual", "stall_watch"):
                if k in form: f[k] = form[k] == "1"
            if f["manual"]: f.update(pct=f["manual_pct"], reason="manual", rpm=f["manual_pct"] * 30)
            if "limit_hours" in form: STATE["filter"]["limit_hours"] = int(form["limit_hours"])
            for k in ("printer_host", "printer_serial", "printer_name"):
                if k in form: STATE["printer"][k[8:]] = form[k]
            if "update_look" in form: u["daily"] = form["update_look"] == "1"
        if self.path == "/api/update/look": u.update(stage="ask", from_file=False, version="9.9.9", newest="9.9.9", newer=True)
        if self.path == "/api/update/ready" and STATE["printer"]["printing"]: return self.out({"ok": False, "error": "printing"})
        if self.path == "/api/filter/reset": STATE["filter"]["run_minutes"] = 0
        self.out({"ok": True, "token": "fake"})

if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    print("http://localhost:%d/" % port); ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
