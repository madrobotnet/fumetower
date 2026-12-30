#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Builds the bitmap fonts in src/fonts/ (run from the project folder: python3 tools/make_fonts.py).

Needs: Node.js with lv_font_conv (cd tools && npm install lv_font_conv), Python fonttools, and the
TTF files in tools/fonts/ (IBM Plex Sans KR and Space Grotesk under the SIL Open Font License,
Material Symbols under Apache 2.0; their licence texts sit beside them).

Fonts made (4 bits per pixel, uncompressed):
  font_kr_18            IBM Plex Sans KR Medium: ASCII + all 2,350 KS X 1001 Hangul syllables, because
                        this size also shows names the user typed (Wi-Fi network, printer)
  font_kr_22, _28       IBM Plex Sans KR SemiBold: ASCII + only the Hangul used in src/ui_strings.h
  font_kr_60            IBM Plex Sans KR SemiBold: only the letters of the resting screen's large words (S_SV_BIG_)
  font_num_28/56/88/104 Space Grotesk 600: digits and a few signs
  font_name_28          Space Grotesk 600: only the letters of "FumeTower"
  font_icon_24/28/36    Material Symbols Rounded: the icons listed in ICONS
"""
import os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F = os.path.join(ROOT, 'tools', 'fonts')
OUT = os.path.join(ROOT, 'src', 'fonts')
CONV = os.path.join(ROOT, 'tools', 'node_modules', '.bin', 'lv_font_conv')
ICONS = {'home': 0xE9B2, 'fan': 0xF168, 'layers': 0xE53B, 'tune': 0xE429, 'wifi': 0xE63E, 'chevron': 0xE5CC,
         'add': 0xE145, 'remove': 0xE15B, 'restart': 0xF053, 'printer': 0xF720, 'wifi_off': 0xE648,
         'schedule': 0xEFD6, 'rest': 0xE1BC, 'chevron_left': 0xE5CB}


def instance(src, dst, **axes):
    if not os.path.exists(dst):
        subprocess.run([sys.executable, '-m', 'fontTools.varLib.instancer', src, '-o', dst, '-q'] +
                       [f'{k}={v}' for k, v in axes.items()], check=True)
    return dst


def conv(name, font, size, ranges=(), symbols=''):
    cmd = [CONV, '--font', font, '--size', str(size), '--bpp', '4', '--format', 'lvgl', '--no-compress',
           '--lv-include', 'lvgl.h', '-o', os.path.join(OUT, name + '.c')]
    for r in ranges:
        cmd += ['-r', r]
    if symbols:
        cmd += ['--symbols', symbols]
    subprocess.run(cmd, check=True)
    print(name, os.path.getsize(os.path.join(OUT, name + '.c')) // 1024, 'KB of C source')


def main():
    os.makedirs(OUT, exist_ok=True)
    text = open(os.path.join(ROOT, 'src', 'ui_strings.h'), encoding='utf-8').read()
    used = ''.join(sorted({ch for s in re.findall(r'"((?:[^"\\]|\\.)*)"', text) for ch in s if ord(ch) > 0x7F}))
    ksx = ''.join(bytes([a, b]).decode('euc-kr') for a in range(0xB0, 0xC9) for b in range(0xA1, 0xFF))
    assert len(ksx) == 2350, len(ksx)
    extra = '·—–…°'
    med = os.path.join(F, 'IBMPlexSansKR-Medium.ttf'); semi = os.path.join(F, 'IBMPlexSansKR-SemiBold.ttf')
    conv('font_kr_18', med, 18, ['0x20-0x7E'], ksx + extra)
    for size in (22, 28):
        conv(f'font_kr_{size}', semi, size, ['0x20-0x7E'], used + extra)
    big = ''.join(sorted(set(''.join(s for line in re.findall(r'\[S_SV_BIG_\w+\]\s*=\s*\{(.*)\}', text) for s in re.findall(r'"([^"]*)"', line)))))
    conv('font_kr_60', semi, 60, [], big)
    num = instance(os.path.join(F, 'SpaceGrotesk[wght].ttf'), os.path.join(F, 'SpaceGrotesk-600.ttf'), wght=600)
    for size in (28, 56, 88, 104):
        conv(f'font_num_{size}', num, size, [], '0123456789%,.-: ')
    conv('font_name_28', num, 28, [], 'FumeTower')
    ico = instance(os.path.join(F, 'MaterialSymbolsRounded.ttf'), os.path.join(F, 'MaterialSymbolsRounded-500.ttf'),
                   wght=500, FILL=0, GRAD=0, opsz=24)
    for size in (24, 28, 36):
        conv(f'font_icon_{size}', ico, size, [','.join(hex(v) for v in ICONS.values())])
    with open(os.path.join(ROOT, 'src', 'ui_icons.h'), 'w', encoding='utf-8') as f:
        f.write('// Made by tools/make_fonts.py: the icons in font_icon_*, as UTF-8 strings.\n#ifndef UI_ICONS_H\n#define UI_ICONS_H\n')
        for k, v in ICONS.items():
            b = chr(v).encode('utf-8')
            f.write(f'#define ICON_{k.upper()} "' + ''.join(f'\\x{x:02X}' for x in b) + f'"   /* U+{v:04X} */\n')
        f.write('#endif\n')
    print('Hangul glyphs used by the 22 and 28 px fonts:', len([c for c in used if '가' <= c <= '힣']))


if __name__ == '__main__':
    main()
