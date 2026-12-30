# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
# Turns the preview's PPM pictures into PNG and one contact sheet (needs Pillow).
import glob, os
from PIL import Image
files = sorted(glob.glob('sim/out/*.ppm'))
for f in files:
    Image.open(f).save(f[:-4] + '.png'); os.remove(f)
for lang in ('ko', 'en'):
    names = ['home_printing', 'home_idle', 'home_due', 'saver_print', 'saver_done', 'saver_idle', 'saver_due', 'fan_auto', 'fan_manual', 'filter', 'filter_due', 'setup', 'rest', 'zones', 'wifi_list', 'wifi_pass', 'wifi_fail', 'info', 'first_setup', 'prn_card', 'prn_list', 'prn_ask', 'prn_code', 'prn_fail_code', 'prn_ok', 'upd_ask', 'upd_load', 'upd_back']
    ims = [Image.open(f'sim/out/{n}_{lang}.png') for n in names]
    cols = 2; rows = (len(ims) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * 800 + (cols + 1) * 16, rows * 480 + (rows + 1) * 16), (60, 64, 68))
    for i, im in enumerate(ims):
        sheet.paste(im, (16 + (i % cols) * 816, 16 + (i // cols) * 496))
    sheet.save(f'sim/out/sheet_{lang}.png')
print(len(files), 'pictures')
