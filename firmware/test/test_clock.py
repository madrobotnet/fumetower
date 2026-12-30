#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Compares the clock's own arithmetic (src/clock_core.c) with this computer's time zone database, for every place on
the list: every hour of 2026 to 2032, and every minute of the two hours round each change to or from summer time."""
import ctypes, datetime as dt, subprocess, sys, zoneinfo
SO = 'test/build/clock_core.so'
subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O1', '-shared', '-fPIC', 'src/clock_core.c', '-o', SO], check=True)
lib = ctypes.CDLL('./' + SO)
class City(ctypes.Structure): _fields_ = [(n, ctypes.c_char_p) for n in ('id', 'ko', 'en', 'posix')]
n = ctypes.c_int.in_dll(lib, 'TZ_CITY_N').value
cities = (City * n).in_dll(lib, 'TZ_CITIES')
lib.tz_offset_min.argtypes = lib.tz_minute_of_day.argtypes = [ctypes.c_char_p, ctypes.c_int64]
start = int(dt.datetime(2026, 1, 1, tzinfo=dt.timezone.utc).timestamp()); end = int(dt.datetime(2033, 1, 1, tzinfo=dt.timezone.utc).timestamp())
checks = bad = 0
for c in cities:
    z = zoneinfo.ZoneInfo(c.id.decode()); last = None
    def compare(t):
        global checks, bad
        local = dt.datetime.fromtimestamp(t, z); want = int(local.utcoffset().total_seconds() // 60); checks += 1
        if lib.tz_offset_min(c.posix, t) != want or lib.tz_minute_of_day(c.posix, t) != local.hour * 60 + local.minute:
            bad += 1
            if bad < 6: print('FAIL', c.id.decode(), local, 'expected', want, 'got', lib.tz_offset_min(c.posix, t))
        return want
    for t in range(start, end, 3600):
        now = compare(t)
        if last is not None and now != last:
            for m in range(t - 7200, t + 7200, 60): compare(m)
        last = now
for m, want in ((-1, False), (0, True), (419, True), (420, False), (1379, False), (1380, True)):
    checks += 1; bad += bool(lib.clock_is_night(m) & 1) != want
bad += lib.tz_find(b'Asia/Seoul') < 0 or lib.tz_find(b'') != -1 or lib.tz_find(b'Mars/Base') != -1
print(f'clock: {checks} checks over {n} places, {bad} failed'); sys.exit(bad > 0)
