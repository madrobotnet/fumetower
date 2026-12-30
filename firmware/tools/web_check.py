# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Clicks through the web page against tools/fake_device.py and checks what reached the device.
    python3 tools/web_check.py          (needs the Python package playwright and a Chrome)"""
import json, os, subprocess, sys, time, urllib.request
from pathlib import Path
from playwright.sync_api import sync_playwright

HERE = Path(__file__).resolve().parent
CHROME = os.environ.get("CHROME", "/usr/bin/google-chrome")
checked = failed = 0
def check(what, ok):
    global checked, failed
    checked += 1
    if not ok: failed += 1; print("FAIL", what)

def device(port, scene):
    srv = subprocess.Popen([sys.executable, str(HERE / "fake_device.py"), str(port), scene], stdout=subprocess.DEVNULL)
    time.sleep(0.8); return srv
def status(port):
    return json.load(urllib.request.urlopen("http://127.0.0.1:%d/api/status" % port))
def open_page(browser, port, size=(390, 780), lang="en"):
    page = browser.new_page(viewport={"width": size[0], "height": size[1]})
    page.add_init_script("localStorage.setItem('ft_lang','%s')" % lang)
    page.goto("http://127.0.0.1:%d/" % port); page.wait_for_selector("#f_why:not(:empty)", state="attached"); return page

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=CHROME, args=["--no-sandbox"])

    srv = device(8781, "printing")
    try:
        page = open_page(browser, 8781)
        check("home shows the fan speed", page.inner_text("#f_pct") == "42")
        check("print progress is shown", page.is_visible("#p_job") and "1 h 12 min left" in page.inner_text("#p_left"))
        check("carbon line", page.inner_text("#c_run") == "158 h left" and page.inner_text("#c_left") == "42 of 200 h used")
        check("no stall warning", not page.is_visible("#f_stall"))
        # the limit dialog: +10 twice, save
        page.click("button[data-t=limit_edit]"); check("limit dialog opens", page.is_visible("#c_edit"))
        check("limit field holds the saved value", page.input_value("#limit_hours") == "200")
        page.click("#c_edit >> text=+10"); page.click("#c_edit >> text=+10"); page.click("#c_edit button.go"); page.wait_for_timeout(500)
        check("limit saved as 220", status(8781)["filter"]["limit_hours"] == 220)
        check("limit dialog closed after saving", not page.is_visible("#c_edit"))
        # typed but dismissed with Esc: nothing saved, the field goes back
        page.click("button[data-t=limit_edit]"); page.fill("#limit_hours", "90"); page.keyboard.press("Escape"); page.wait_for_timeout(2500)
        check("Esc saves nothing", status(8781)["filter"]["limit_hours"] == 220)
        page.click("button[data-t=limit_edit]"); check("the field shows the saved value again", page.input_value("#limit_hours") == "220")
        # the run time so far
        page.click("#c_now"); check("run time so far goes into the field", page.input_value("#limit_hours") == "42")
        page.click("#c_edit button.go"); page.wait_for_timeout(500)
        check("limit saved as 42", status(8781)["filter"]["limit_hours"] == 42)
        # out-of-range typing is brought into 10..500
        page.click("button[data-t=limit_edit]"); page.fill("#limit_hours", "3"); page.click("#c_edit button.go"); page.wait_for_timeout(500)
        check("3 is saved as 10", status(8781)["filter"]["limit_hours"] == 10)
        # manual speed
        page.evaluate("const e=document.getElementById('manual_pct');e.value=70;e.dispatchEvent(new Event('input',{bubbles:true}));e.dispatchEvent(new Event('change',{bubbles:true}))")
        page.wait_for_timeout(400); check("slider alone does not switch to manual", status(8781)["fan"]["manual"] is False and status(8781)["fan"]["manual_pct"] == 70)
        page.check("#manual"); page.wait_for_timeout(600)
        st = status(8781)["fan"]; check("manual on at 70 %", st["manual"] is True and st["pct"] == 70)
        page.wait_for_timeout(2300); check("home follows: 70 and the reason", page.inner_text("#f_pct") == "70" and page.inner_text("#f_why") == "set by hand")
        # tabs
        page.click("#t_set"); check("settings view", page.is_visible("#v_set") and not page.is_visible("#v_home"))
        check("on a phone the Wi-Fi card starts closed", not page.is_visible("#wifi_ssid"))
        page.reload(); page.wait_for_selector("#f_why:not(:empty)", state="attached"); check("the tab is remembered", page.is_visible("#v_set"))
        page.close()
        wide = open_page(browser, 8781, (1280, 800), "ko"); wide.click("#t_set")
        check("on a wide screen every settings card is open", wide.is_visible("#wifi_ssid") and wide.is_visible("#pw_cur"))
        # the fan's two pins
        check("pins start on P4", wide.input_value("#pwm_pin") == "17" and wide.input_value("#tach_pin") == "18")
        wide.select_option("#pwm_pin", "12")
        check("the PWM pin cannot be picked for the tachometer too", wide.eval_on_selector("#tach_pin option[value='12']", "o=>o.disabled") and not wide.eval_on_selector("#tach_pin option[value='11']", "o=>o.disabled"))
        wide.select_option("#tach_pin", "11")
        check("nor the tachometer pin for PWM", wide.eval_on_selector("#pwm_pin option[value='11']", "o=>o.disabled"))
        wide.click("button[onclick='saveFan()']"); wide.wait_for_timeout(700)
        st = status(8781)["fan"]; check("both pins are saved", st["pwm_pin"] == 12 and st["tach_pin"] == 11)
        check("the hint names the limits of P2", "P2" in wide.inner_text("p[data-t=pins_hint]"))
        wide.click("#t_home"); a = wide.eval_on_selector(".hero", "e=>e.getBoundingClientRect().bottom")
        b = wide.eval_on_selector("#c_box", "e=>e.closest('section').getBoundingClientRect().bottom")
        check("wide: the fan card ends level with the carbon card", abs(a - b) < 1)
        check("Korean texts", wide.inner_text("#t_home") == "홈" and "시간 남음" in wide.inner_text("#c_run"))
        wide.close()
    finally:
        srv.terminate()

    srv = device(8782, "due")
    try:
        page = open_page(browser, 8782)
        check("due: the reminder shows", page.is_visible("#c_due") and "low" in page.get_attribute("#c_box", "class"))
        page.click("#c_done"); check("replace dialog opens", page.is_visible("#c_swap"))
        check("the offer names the run time", "203 h" in page.inner_text("#c_keep_t"))
        page.click("#c_swap >> button[data-t=cancel]"); page.wait_for_timeout(300)
        check("cancel changes nothing", status(8782)["filter"]["run_minutes"] == 203 * 60)
        page.click("#c_done"); page.check("#c_keep"); page.click("#c_swap button.go"); page.wait_for_timeout(700)
        st = status(8782)["filter"]; check("replaced with the box ticked: time 0, limit 203", st["run_minutes"] == 0 and st["limit_hours"] == 203)
        page.wait_for_timeout(2300); check("the reminder is gone", not page.is_visible("#c_due"))
        page.close()
    finally:
        srv.terminate()

    srv = device(8783, "due")
    try:
        page = open_page(browser, 8783)
        page.click("#c_done"); page.click("#c_swap button.go"); page.wait_for_timeout(700)
        st = status(8783)["filter"]; check("replaced without the box: time 0, limit stays 200", st["run_minutes"] == 0 and st["limit_hours"] == 200)
        page.close()
    finally:
        srv.terminate()

    srv = device(8784, "stalled")
    try:
        page = open_page(browser, 8784, lang="ko")
        check("stalled: the warning shows", page.is_visible("#f_stall") and "팬이 돌지 않아요" in page.inner_text("#f_stall"))
        page.close()
    finally:
        srv.terminate()
    # new firmware: a file, the question on the tower's screen, what the page says meanwhile
    def image(name=b"FumeTower jc8048w550", first=0xE9):
        b = bytearray(200000); b[0] = first; b[48:53] = b"0.9.1"; b[80:80 + len(name)] = name; return bytes(b)
    def pick(page, data): page.set_input_files("#u_file", files=[{"name": "x-update.bin", "mimeType": "application/octet-stream", "buffer": data}])
    srv = device(8785, "idle")
    try:
        page = open_page(browser, 8785, (1280, 800)); page.click("#t_set"); page.wait_for_timeout(300)
        check("the running version shows", page.inner_text("#ver").startswith("FumeTower 0.") and page.inner_text("#u_state") == "This is the newest version.")
        page.click("#u_send"); page.wait_for_timeout(200); check("no file: the page says so", "Choose a file" in page.inner_text("#msg"))
        pick(page, b"hello"); page.click("#u_send"); page.wait_for_timeout(400)
        check("a file that is no firmware is not sent", "not an update" in page.inner_text("#msg") and "received" not in status(8785))
        pick(page, image(b"Something else")); page.click("#u_send"); page.wait_for_timeout(400)
        check("nor is another program for this chip", "not an update" in page.inner_text("#msg") and "received" not in status(8785))
        pick(page, image(b"FumeTower other")); page.click("#u_send"); page.wait_for_timeout(700)
        check("the tower's own refusal is shown", "another board" in page.inner_text("#msg"))
        pick(page, image()); page.click("#u_send"); page.wait_for_timeout(700)
        st = status(8785); check("the file arrives whole", st["received"] == 200000 and st["update"]["version"] == "0.9.1")
        check("then the page points to the screen", "Tap Install" in page.inner_text("#msg") and "Tap Install" in page.inner_text("#u_state"))
        check("the button and the bar are back to rest", page.is_enabled("#u_send") and not page.is_visible("#u_box"))
        page.uncheck("#update_look"); page.wait_for_timeout(500); check("the daily look can be switched off", status(8785)["update"]["daily"] is False)
        page.click("#u_look"); page.wait_for_timeout(500); check("look now", "Version 9.9.9 is out" in page.inner_text("#u_state"))
        page.close()
    finally:
        srv.terminate()
    srv = device(8786, "printing")
    try:
        page = open_page(browser, 8786, (1280, 800), "ko"); page.click("#t_set")
        pick(page, image()); page.click("#u_send"); page.wait_for_timeout(500)
        check("not during a print", "출력 중" in page.inner_text("#msg") and "received" not in status(8786))
        page.close()
    finally:
        srv.terminate()
    srv = device(8787, "went_back")
    try:
        page = open_page(browser, 8787, (1280, 800), "ko"); page.click("#t_set"); page.wait_for_timeout(300)
        check("a version that did not work out is named", page.inner_text("#u_state").startswith("9.9.9 버전이"))
        page.close()
    finally:
        srv.terminate()
    browser.close()

print("web page: %d checks, %d failed" % (checked, failed)); sys.exit(1 if failed else 0)
