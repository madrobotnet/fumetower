#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
# Builds and runs the PC preview (from the project folder: sh sim/build.sh). Needs gcc and the LVGL
# sources PlatformIO downloaded (run `pio run` once first). Pictures land in sim/out/.
set -e
L=.pio/libdeps/esp32-8048S043C/lvgl
B=sim/build
mkdir -p $B sim/out
CF="-O1 -w -DLV_CONF_INCLUDE_SIMPLE -Iinclude -I$L -I$L/src"
find $L/src -name '*.c' > $B/lv.list
ls src/fonts/*.c src/ui.c src/ui_mark.c src/clock_core.c sim/sim.c >> $B/lv.list
cat $B/lv.list | xargs -P 8 -I{} sh -c 'o='$B'/$(echo {} | tr "/." "__").o; [ "$o" -nt {} ] || gcc '"$CF"' -c {} -o "$o"'
gcc $B/*.o -lm -o $B/preview
./$B/preview
python3 sim/to_png.py
