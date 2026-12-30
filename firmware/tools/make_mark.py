#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Draws the FumeTower icon (run from the firmware folder: python3 tools/make_mark.py). Needs cairosvg and Pillow.

  ../icon/*.svg, *.png   the icon for pages and shops: on a dark ground, on a light one, in one colour, as an app tile
  src/ui_mark.c          its hood and legs as an 8 bit mask for the resting screen; the drawer is drawn by ui.c, because
                         it fills to the amount of carbon that is left
"""
import io, os
import cairosvg
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICON = os.path.join(os.path.dirname(ROOT), 'icon')
HOOD = 'M42 4H54A2 2 0 0 1 56 6V11C56 23 63 29 71.5 31.5A2.2 2.2 0 0 1 73 33.6V40H23V33.6A2.2 2.2 0 0 1 24.5 31.5C33 29 40 23 40 11V6A2 2 0 0 1 42 4Z'
LEGS = 'M31 70L24.5 89M65 70L71.5 89'
# the drawer with its pull cut out, so that whatever is behind the icon shows through
DRAWER = 'M23 44H73V72A3.5 3.5 0 0 1 69.5 75.5H26.5A3.5 3.5 0 0 1 23 72ZM39 53A3 3 0 0 0 39 59H57A3 3 0 0 0 57 53Z'
SCALE, X0, Y0, X1, Y1 = 3.125, 21.4, 4, 74.6, 92.08         # the part of the 96 x 96 drawing the screen's mask covers


def legs(c): return f'<path d="{LEGS}" fill="none" stroke="{c}" stroke-width="6" stroke-linecap="round"/>'
def shape(ink, acc): return f'{legs(ink)}<path fill="{ink}" d="{HOOD}"/><path fill="{acc}" fill-rule="evenodd" d="{DRAWER}"/>'
def svg(body, box='0 0 96 96'): return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{box}">{body}</svg>'


def main():
    os.makedirs(ICON, exist_ok=True)
    tile = f'<rect width="512" height="512" rx="116" fill="#B4CF6A"/><g transform="translate(76 76) scale(3.75)">{shape("#1A2407", "#FBFDF4")}</g>'
    sets = {'fumetower-dark': svg(shape('#EEF2F3', '#B4CF6A')), 'fumetower-light': svg(shape('#23241F', '#66793A')),
            'fumetower-mono': svg(shape('#141414', '#141414')), 'fumetower-tile': svg(tile, '0 0 512 512')}
    for name, s in sets.items():
        open(os.path.join(ICON, name + '.svg'), 'w').write(s + '\n')
        cairosvg.svg2png(bytestring=s.encode(), write_to=os.path.join(ICON, name + '.png'), output_width=1024, output_height=1024)
    w, h = round((X1 - X0) * SCALE), round((Y1 - Y0) * SCALE)
    mask = svg(f'{legs("#fff")}<path fill="#fff" d="{HOOD}"/>', f'{X0} {Y0} {X1 - X0} {Y1 - Y0}')
    png = cairosvg.svg2png(bytestring=mask.encode(), output_width=w, output_height=h)
    a = Image.open(io.BytesIO(png)).convert('RGBA').getchannel('A')
    data = a.tobytes()
    with open(os.path.join(ROOT, 'src', 'ui_mark.c'), 'w') as f:
        f.write('// Made by tools/make_mark.py: the hood and legs of the icon, one byte of cover for each pixel.\n#include "lvgl.h"\n'
                f'static const uint8_t cover[{len(data)}] = {{\n')
        for i in range(0, len(data), 32):
            f.write(','.join(map(str, data[i:i + 32])) + ',\n')
        f.write('};\nconst lv_image_dsc_t ui_mark = {\n  .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, '
                f'.w = {w}, .h = {h}, .stride = {w}}},\n  .data_size = sizeof cover,\n  .data = cover,\n}};\n')
    print(f'mask {w} x {h}, {len(data)} bytes; icon in', ICON)


main()
