// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
#include "clock_core.h"
#include "tz_cities.h"
#include <string.h>

int tz_find(const char *id) {
  for (int i = 0; id && id[0] && i < TZ_CITY_N; i++) if (!strcmp(TZ_CITIES[i].id, id)) return i;
  return -1;
}

// ---- calendar: days since 1 January 1970 and back (the well-known arithmetic on years that start in March)
static int64_t day_of(int y, int m, int d) {
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400;
  int yoe = (int)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + (yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
static int year_of(int64_t day) {
  day += 719468;
  int64_t era = (day >= 0 ? day : day - 146096) / 146097;
  int doe = (int)(day - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  return (int)(yoe + era * 400) + (mp >= 10);
}
static int64_t floor_div(int64_t a, int64_t b) { return a / b - (a % b < 0); }

// ---- reading a rule
static const char *skip_name(const char *p) {            // "KST" or "<+0330>"
  if (*p == '<') { while (*p && *p != '>') p++; return *p ? p + 1 : p; }
  while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) p++;
  return p;
}
static const char *number(const char *p, int *v) { *v = 0; while (*p >= '0' && *p <= '9') *v = *v * 10 + (*p++ - '0'); return p; }
static const char *hms(const char *p, int *seconds) {    // [+-]h[:mm[:ss]]; the hour may be up to 167
  int sign = 1, h, m = 0, s = 0;
  if (*p == '-') { sign = -1; p++; } else if (*p == '+') p++;
  p = number(p, &h);
  if (*p == ':') { p = number(p + 1, &m); if (*p == ':') p = number(p + 1, &s); }
  *seconds = sign * (h * 3600 + m * 60 + s);
  return p;
}
// ",Mm.w.d[/time]": that weekday of that week of that month (week 5: the last one). As seconds of local time.
static const char *change(const char *p, int year, int64_t *at) {
  int m, w, d, t = 7200;
  if (p[0] != ',' || p[1] != 'M') return NULL;
  p = number(p + 2, &m);
  if (*p != '.' || m < 1 || m > 12) return NULL;
  p = number(p + 1, &w);
  if (*p != '.' || w < 1 || w > 5) return NULL;
  p = number(p + 1, &d);
  if (d > 6) return NULL;
  if (*p == '/') p = hms(p + 1, &t);
  int64_t first = day_of(year, m, 1), next = m == 12 ? day_of(year + 1, 1, 1) : day_of(year, m + 1, 1);
  int weekday = (int)(((first + 4) % 7 + 7) % 7);        // 1 January 1970 was a Thursday
  int64_t day = first + (d - weekday + 7) % 7 + (w - 1) * 7;
  while (day >= next) day -= 7;
  *at = day * 86400 + t;
  return p;
}

int tz_offset_min(const char *posix, int64_t utc) {
  int west, east_std, east_dst;
  const char *p = hms(skip_name(posix), &west);
  east_std = -west;
  if (!*p) return east_std / 60;
  p = skip_name(p);
  east_dst = east_std + 3600;
  if (*p && *p != ',') { p = hms(p, &west); east_dst = -west; }
  int year = year_of(floor_div(utc + east_std, 86400));
  int64_t on, off;
  p = change(p, year, &on);
  if (!p || !change(p, year, &off)) return east_std / 60;
  on -= east_std; off -= east_dst;                       // the first is told in standard time, the second in summer time
  bool summer = on < off ? utc >= on && utc < off : utc >= on || utc < off;      // south of the equator it spans the new year
  return (summer ? east_dst : east_std) / 60;
}

int tz_minute_of_day(const char *posix, int64_t utc) {
  int64_t local = floor_div(utc, 60) + tz_offset_min(posix, utc);
  return (int)(local - floor_div(local, 1440) * 1440);
}

bool clock_is_night(int minute) { return minute >= 0 && (minute >= 23 * 60 || minute < 7 * 60); }
