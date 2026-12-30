#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Fails when src/ui_strings.h holds a character that the 22 px or 28 px font does not have (it would show as a box).
Run from the firmware folder: python3 tools/check_fonts.py. After changing a text, rebuild the fonts (tools/make_fonts.py)."""
import re, sys
text = open('src/ui_strings.h', encoding='utf-8').read()
used = {ch for s in re.findall(r'"((?:[^"\\]|\\.)*)"', text) for ch in s if ord(ch) > 0x7F}
bad = 0
for size in (22, 28):
    src = open('src/fonts/font_kr_%d.c' % size, encoding='utf-8').read()
    have = {chr(int(h, 16)) for h in re.findall(r'/\* U\+([0-9A-Fa-f]{4,6}) ', src)}
    missing = sorted(used - have)
    if missing:
        bad += 1
        print('font_kr_%d: missing' % size, ' '.join(missing))
print('fonts: FAILED' if bad else 'fonts: every character of the screen texts is in the 22 and 28 px fonts')
sys.exit(1 if bad else 0)
