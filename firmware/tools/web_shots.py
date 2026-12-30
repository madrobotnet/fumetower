# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Screenshots of the web page for docs/, taken from tools/fake_device.py with a headless Chrome.
    python3 tools/web_shots.py out_dir          (needs the Python package playwright and a Chrome)"""
import subprocess, sys, time, os
from pathlib import Path
from playwright.sync_api import sync_playwright

HERE = Path(__file__).resolve().parent
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
CHROME = os.environ.get("CHROME", "/usr/bin/google-chrome")
SHOTS = [("printing", "home", 8771, ""), ("due", "home", 8772, ""), ("stalled", "home", 8773, ""), ("printing", "set", 8774, ""),
         ("printing", "home", 8775, "c_edit"), ("due", "home", 8776, "c_swap")]
SIZES = {"phone": (390, 780), "pc": (1280, 800)}
errors = []
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=CHROME, args=["--no-sandbox"])
    for scene, tab, port, panel in SHOTS:
        srv = subprocess.Popen([sys.executable, str(HERE / "fake_device.py"), str(port), scene], stdout=subprocess.DEVNULL)
        time.sleep(0.8)
        try:
            for lang in ("ko", "en"):
                for size, (w, h) in SIZES.items():
                    page = browser.new_page(viewport={"width": w, "height": h}, device_scale_factor=2 if size == "phone" else 1)
                    page.on("pageerror", lambda e: errors.append(str(e)))
                    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
                    page.add_init_script("localStorage.setItem('ft_lang','%s');localStorage.setItem('ft_tab','%s')" % (lang, tab))
                    page.goto("http://127.0.0.1:%d/" % port); page.wait_for_selector("#f_why:not(:empty)", state="attached")
                    if panel: page.evaluate("openP('%s')" % panel); page.wait_for_timeout(300)
                    page.screenshot(path=str(out / ("web_%s_%s%s_%s_%s.png" % (tab, scene, "_" + panel if panel else "", size, lang))), full_page=True)
                    page.close()
        finally:
            srv.terminate()
    browser.close()
print("errors:", errors or "none")
