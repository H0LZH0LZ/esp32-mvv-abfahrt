#include "zeit.h"
#include <stdio.h>
#include <string.h>

// Tage seit 1.1.1970 (Verfahren nach Howard Hinnant, gemeinfrei)
static int32_t days(int y, int m, int d) {
  y -= m <= 2;
  const int32_t  era = (y >= 0 ? y : y - 399) / 400;
  const uint32_t yoe = uint32_t(y - era * 400);
  const uint32_t doy = uint32_t((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
  return era * 146097 + int32_t(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

static int yearOf(uint32_t utc) {
  int y = 1970 + int(utc / 31556952);
  while (uint32_t(days(y + 1, 1, 1)) * 86400u <= utc) y++;
  while (uint32_t(days(y, 1, 1)) * 86400u > utc) y--;
  return y;
}

uint32_t utcFromCivil(int y, int mo, int d, int h, int mi, int s) {
  return uint32_t(days(y, mo, d)) * 86400u + uint32_t(h * 3600 + mi * 60 + s);
}

void civilFromUtc(uint32_t utc, int& y, int& mo, int& d) {
  const int32_t t = int32_t(utc / 86400);
  y = yearOf(utc);
  mo = 12;
  while (days(y, mo, 1) > t) mo--;
  d = int(t - days(y, mo, 1)) + 1;
}

static bool num(const char*& p, int digits, int& out) {
  out = 0;
  while (digits--) {
    if (*p < '0' || *p > '9') return false;
    out = out * 10 + (*p++ - '0');
  }
  return true;
}

uint32_t parseIso(const char* p) {
  int y, mo, d, h, mi, s = 0, oh = 0, om = 0;
  if (!p || !num(p, 4, y) || *p++ != '-' || !num(p, 2, mo) || *p++ != '-' || !num(p, 2, d)) return 0;
  if (*p != 'T' && *p != ' ') return 0;
  p++;
  if (!num(p, 2, h) || *p++ != ':' || !num(p, 2, mi)) return 0;
  if (*p == ':') { p++; if (!num(p, 2, s)) return 0; }
  if (*p == '.') { p++; while (*p >= '0' && *p <= '9') p++; }
  if (y < 1971 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60) return 0;
  uint32_t t = utcFromCivil(y, mo, d, h, mi, s);
  if (*p == '+' || *p == '-') {
    const bool minus = *p++ == '-';
    if (!num(p, 2, oh)) return 0;
    if (*p == ':') p++;
    if (!num(p, 2, om)) return 0;
    const uint32_t off = uint32_t(oh * 3600 + om * 60);
    t = minus ? t + off : t - off;
  }
  return t;
}

// EU-Regel: letzter Sonntag im März bis letzter Sonntag im Oktober, jeweils 1:00 Uhr UTC
int localOffset(uint32_t utc) {
  const int y = yearOf(utc);
  const int32_t mar = days(y, 3, 31), oct = days(y, 10, 31);
  const uint32_t from = uint32_t(mar - (mar + 4) % 7) * 86400u + 3600;    // Tag 0 war ein Donnerstag
  const uint32_t to   = uint32_t(oct - (oct + 4) % 7) * 86400u + 3600;
  return utc >= from && utc < to ? 7200 : 3600;
}

int localMinutes(uint32_t utc) { return int((utc + uint32_t(localOffset(utc))) % 86400u / 60u); }

void formatClock(uint32_t utc, char out[6]) {
  const unsigned m = unsigned(localMinutes(utc)) % 1440u;
  out[0] = char('0' + m / 600); out[1] = char('0' + m / 60 % 10); out[2] = ':';
  out[3] = char('0' + m % 60 / 10); out[4] = char('0' + m % 10); out[5] = 0;
}
