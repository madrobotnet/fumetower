#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
"""Writes src/tz_cities.h, the list of places on the time zone page (run from the firmware folder: python3 tools/make_zones.py).

The rule of each place (its offset and when summer time starts and ends) is read from this computer's own time zone
database: the last line of a file in /usr/share/zoneinfo is the rule in force from now on, in the POSIX form that
src/clock_core.c reads. Run it again when a country changes its rules.
"""
import os

ZONES = '/usr/share/zoneinfo'
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src', 'tz_cities.h')
CITIES = """Pacific/Honolulu|호놀룰루|Honolulu
America/Anchorage|앵커리지|Anchorage
America/Los_Angeles|로스앤젤레스|Los Angeles
America/Phoenix|피닉스|Phoenix
America/Denver|덴버|Denver
America/Chicago|시카고|Chicago
America/Mexico_City|멕시코시티|Mexico City
America/New_York|뉴욕|New York
America/Toronto|토론토|Toronto
America/Bogota|보고타|Bogota
America/Halifax|핼리팩스|Halifax
America/Santiago|산티아고|Santiago
America/St_Johns|세인트존스|St. John's
America/Sao_Paulo|상파울루|Sao Paulo
America/Argentina/Buenos_Aires|부에노스아이레스|Buenos Aires
Atlantic/Azores|아조레스|Azores
Europe/London|런던|London
Europe/Lisbon|리스본|Lisbon
Europe/Paris|파리|Paris
Europe/Berlin|베를린|Berlin
Europe/Madrid|마드리드|Madrid
Europe/Rome|로마|Rome
Europe/Amsterdam|암스테르담|Amsterdam
Europe/Prague|프라하|Prague
Europe/Warsaw|바르샤바|Warsaw
Europe/Stockholm|스톡홀름|Stockholm
Africa/Lagos|라고스|Lagos
Europe/Athens|아테네|Athens
Europe/Helsinki|헬싱키|Helsinki
Europe/Kyiv|키이우|Kyiv
Africa/Cairo|카이로|Cairo
Africa/Johannesburg|요하네스버그|Johannesburg
Asia/Jerusalem|예루살렘|Jerusalem
Europe/Istanbul|이스탄불|Istanbul
Europe/Moscow|모스크바|Moscow
Asia/Riyadh|리야드|Riyadh
Africa/Nairobi|나이로비|Nairobi
Asia/Tehran|테헤란|Tehran
Asia/Dubai|두바이|Dubai
Asia/Karachi|카라치|Karachi
Asia/Kolkata|델리|Delhi
Asia/Kathmandu|카트만두|Kathmandu
Asia/Dhaka|다카|Dhaka
Asia/Yangon|양곤|Yangon
Asia/Bangkok|방콕|Bangkok
Asia/Ho_Chi_Minh|호찌민|Ho Chi Minh City
Asia/Jakarta|자카르타|Jakarta
Asia/Shanghai|상하이|Shanghai
Asia/Hong_Kong|홍콩|Hong Kong
Asia/Taipei|타이베이|Taipei
Asia/Singapore|싱가포르|Singapore
Asia/Manila|마닐라|Manila
Australia/Perth|퍼스|Perth
Asia/Seoul|서울|Seoul
Asia/Tokyo|도쿄|Tokyo
Australia/Darwin|다윈|Darwin
Australia/Adelaide|애들레이드|Adelaide
Australia/Brisbane|브리즈번|Brisbane
Australia/Sydney|시드니|Sydney
Pacific/Auckland|오클랜드|Auckland"""


def rule(zone):
    data = open(os.path.join(ZONES, zone), 'rb').read()
    assert data[:4] == b'TZif' and data[4:5] >= b'2', zone
    return data.rstrip(b'\n').rsplit(b'\n', 1)[1].decode()


rows = [line.split('|') for line in CITIES.splitlines()]
with open(OUT, 'w', encoding='utf-8') as f:
    f.write('// Made by tools/make_zones.py from the time zone database: places, west to east, and their POSIX time zone rules.\n'
            '#ifndef TZ_CITIES_H\n#define TZ_CITIES_H\n#include "clock_core.h"\nconst tz_city_t TZ_CITIES[] = {\n')
    for zone, ko, en in rows:
        f.write(f'  {{"{zone}", "{ko}", "{en}", "{rule(zone)}"}},\n')
    f.write('};\nconst int TZ_CITY_N = sizeof TZ_CITIES / sizeof TZ_CITIES[0];\n#endif\n')
print(len(rows), 'places')
