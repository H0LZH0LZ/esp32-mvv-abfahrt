#include "tafel.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "colors.h"
#include "parse.h"
#include "zeit.h"

namespace {
constexpr int      HEAD_H     = 26;
constexpr uint32_t STALE_S    = 90;       // älter: Alter der Daten in der Kopfzeile
constexpr uint32_t GONE_S     = 10;       // so lange bleibt eine Abfahrt nach ihrer Zeit stehen
constexpr uint32_t INFO_MS    = 30000;
constexpr uint32_t WAKE_MS    = 60000;    // nachts nach Tastendruck
constexpr int      SCROLL_PPS = 22;       // Laufschrift, Pixel je Sekunde

struct Theme { uint16_t bg, headBg, headFg, fg, mute, line, red, amber; };
const Theme THEMES[2] = {   // Dunkelblau, Schwarz
  {rgb(0x0B1A4A), rgb(0x1B2F73), 0xFFFF, 0xFFFF, rgb(0xB4C0E4), rgb(0x2A3E84), rgb(0xFF6A5E), rgb(0xFFC83D)},
  {rgb(0x101013), rgb(0x101013), 0xFFFF, 0xFFFF, rgb(0xA8A8B2), rgb(0x33333A), rgb(0xFF6459), rgb(0xFFC83D)},
};
const Theme& theme(const Settings& s) { return THEMES[s[P_STYLE]]; }

uint32_t hashOf(const Departure& d) {
  uint32_t h = 2166136261u ^ d.planned;
  for (const char* p = d.line; *p; p++) h = (h ^ uint8_t(*p)) * 16777619u;
  for (const char* p = d.dest; *p; p++) h = (h ^ uint8_t(*p)) * 16777619u;
  return h;
}

int delayMin(const Departure& d) {
  if (!d.realtime || d.cancelled || d.expected <= d.planned) return 0;
  const uint32_t m = (d.expected - d.planned) / 60;
  return m < 999 ? int(m) : 999;
}
int minutesLeft(const Departure& d, uint32_t now) { return d.expected > now ? int((d.expected - now) / 60) : 0; }

void ageText(char* out, size_t n, uint32_t s, bool en) {
  const unsigned m = s / 60;
  if (m < 60) snprintf(out, n, en ? "%u min ago" : "vor %u min", m ? m : 1);
  else if (m < 48 * 60) snprintf(out, n, en ? "%u h ago" : "vor %u Std.", m / 60);
  else snprintf(out, n, en ? "%u days ago" : "vor %u Tagen", m / 1440);
}

bool replace(char* s, size_t size, const char* from, const char* to) {
  char* p = strstr(s, from);
  if (!p) return false;
  const size_t a = strlen(from), b = strlen(to), rest = strlen(p + a) + 1;
  if (size_t(p - s) + b + rest > size) return false;
  memmove(p + b, p + a, rest);
  memcpy(p, to, b);
  return true;
}

void ellipsis(char* s, size_t size, const Font& f, int w) {
  size_t n = strlen(s);
  if (n + 4 > size) n = size - 4;
  while (n) {
    n--;
    while (n && (uint8_t(s[n]) & 0xC0) == 0x80) n--;
    while (n && (s[n - 1] == ' ' || s[n - 1] == '-' || s[n - 1] == ',')) n--;
    strcpy(s + n, "…");
    if (Canvas::width(s, f) <= w) return;
  }
}
}  // namespace

const char* modeName(int m, bool en) {
  static const char* const DE[] = {"S-Bahn", "U-Bahn", "Tram", "Bus", "Zug"};
  static const char* const EN[] = {"S-Bahn", "U-Bahn", "Tram", "Bus", "Train"};
  return m < 0 || m >= MODE_COUNT ? "" : (en ? EN : DE)[m];
}

void shorten(char* out, size_t size, const char* in, const Font& f, int w) {
  copyText(out, size, in);
  if (Canvas::width(out, f) <= w) return;
  // Zusatz in Klammern ("Karlsplatz (Stachus)") zuerst weglassen
  if (char* p = strstr(out, " (")) {
    if (char* q = strchr(p, ')')) memmove(p, q + 1, strlen(q + 1) + 1);
    if (Canvas::width(out, f) <= w) return;
  }
  static const char* const STEPS[][2] = {
    {"Hauptbahnhof", "Hbf"}, {"Bahnhof", "Bf."}, {"Einkaufszentrum", "EKZ"}, {"Forschungszentrum", "Forsch.-Z."},
    {"Straße", "Str."}, {"straße", "str."}, {"München ", ""}, {"Klinikum", "Klin."}, {"Seniorenzentrum", "Seniorenz."},
    {"platz", "pl."}, {"Platz", "Pl."},
  };
  for (const auto& s : STEPS)
    if (replace(out, size, s[0], s[1]) && Canvas::width(out, f) <= w) return;
  for (const char* cut : {" ü. ", " via "})         // Umweg weglassen, das Ziel steht davor
    if (char* p = strstr(out, cut)) { *p = 0; if (Canvas::width(out, f) <= w) return; }
  ellipsis(out, size, f, w);
}

// ---------------------------------------------------------------- Haltestellen und Daten
void Tafel::setStops(const Stop* s, int n) {
  if (n > MAX_STOPS) n = MAX_STOPS;
  char curId[sizeof(Stop::id)];
  copyText(curId, sizeof(curId), stopN ? stops[cur].id : "");
  // Abfahrten mitnehmen. Eigener Zwischenspeicher wäre 35 KB groß, darum vor Ort tauschen
  for (int i = 0; i < n; i++) {
    int k = i;
    while (k < stopN && strcmp(stops[k].id, s[i].id)) k++;
    if (k < stopN && k != i) {
      for (int j = 0; j < MAX_DEPS; j++) { const Departure t = boards[i].d[j]; boards[i].d[j] = boards[k].d[j]; boards[k].d[j] = t; }
      const int tn = boards[i].n; boards[i].n = boards[k].n; boards[k].n = tn;
      const uint32_t ta = boards[i].at; boards[i].at = boards[k].at; boards[k].at = ta;
      const Fault tf = boards[i].fault; boards[i].fault = boards[k].fault; boards[k].fault = tf;
      const Stop ts = stops[i]; stops[i] = stops[k]; stops[k] = ts;
    } else if (k >= stopN) {                         // neu: auf Platz i, der alte Bewohner rückt nach hinten
      if (i < stopN && stopN < MAX_STOPS) { boards[stopN] = boards[i]; stops[stopN] = stops[i]; stopN++; }
      boards[i].n = 0; boards[i].at = 0; boards[i].fault = Fault::None;
      if (i >= stopN) stopN = i + 1;
    }
    stops[i] = s[i];
  }
  for (int i = n; i < MAX_STOPS; i++) { boards[i].n = 0; boards[i].at = 0; boards[i].fault = Fault::None; }
  stopN = n;
  cur = 0;
  for (int i = 0; i < n; i++) if (!strcmp(stops[i].id, curId)) { cur = i; break; }
  mode = -1;
}

void Tafel::select(int i, uint32_t ms) {
  if (i < 0 || i >= stopN) return;
  if (i != cur) { mode = -1; slideN = 0; }
  cur = i;
  cycleAt = scrollAt = ms;
}

void Tafel::setDepartures(const char* id, const Departure* d, int n, uint32_t now) {
  for (int i = 0; i < stopN; i++) {
    if (strcmp(stops[i].id, id)) continue;
    Board& b = boards[i];
    b.n = n < MAX_DEPS ? n : MAX_DEPS;
    memcpy(b.d, d, sizeof(Departure) * size_t(b.n));
    b.at = now;
    b.fault = Fault::None;
  }
}

void Tafel::setFault(const char* id, Fault f) {
  for (int i = 0; i < stopN; i++) if (!strcmp(stops[i].id, id)) boards[i].fault = f;
}

int Tafel::realtimeCount(int i) const {
  int n = 0;
  for (int k = 0; k < boards[i].n; k++) n += boards[i].d[k].realtime;
  return n;
}

void Tafel::dropData() { for (Board& b : boards) { b.n = 0; b.at = 0; b.fault = Fault::None; } }

// ---------------------------------------------------------------- Tasten, Helligkeit
bool Tafel::nightNow(uint32_t now) const {
  if (!cfg[P_NIGHT] || !now || cfg[P_NIGHT_FROM] == cfg[P_NIGHT_TO]) return false;
  const int m = localMinutes(now), a = cfg[P_NIGHT_FROM], b = cfg[P_NIGHT_TO];
  return a < b ? m >= a && m < b : m >= a || m < b;
}

int Tafel::brightness(uint32_t now, uint32_t ms) const {
  if (dark) return 0;
  if (infoOn || int32_t(wakeUntil - ms) > 0 || !nightNow(now)) return cfg[P_BACKLIGHT];
  return cfg[P_NIGHT_LIGHT] < cfg[P_BACKLIGHT] ? cfg[P_NIGHT_LIGHT] : cfg[P_BACKLIGHT];
}

bool Tafel::wake(uint32_t now, uint32_t ms) {
  const bool asleep = brightness(now, ms) == 0;
  dark = false;
  if (nightNow(now)) wakeUntil = ms + WAKE_MS;
  return asleep;
}

void Tafel::bootShort(uint32_t now, uint32_t ms) {
  if (wake(now, ms)) return;
  if (infoOn) { infoOn = false; return; }
  if (stopN) select((cur + 1) % stopN, ms);
}

void Tafel::bootLong(uint32_t ms) { dark = false; infoOn = true; infoAt = ms; }

void Tafel::keyShort(uint32_t now, uint32_t ms) {
  if (wake(now, ms)) return;
  if (infoOn) { infoOn = false; return; }
  if (!stopN) return;
  // Nur Verkehrsmittel anbieten, die es an dieser Haltestelle gerade gibt
  uint8_t have = 0;
  for (int i = 0; i < boards[cur].n; i++) if (matches(boards[cur].d[i], stops[cur])) have |= uint8_t(1 << boards[cur].d[i].mode);
  do mode++; while (mode < MODE_COUNT && !(have >> mode & 1));
  if (mode >= MODE_COUNT) mode = -1;
  slideN = 0;
  cycleAt = scrollAt = ms;
}

void Tafel::keyLong(uint32_t now, uint32_t ms) {
  if (wake(now, ms)) return;
  infoOn = false;
  dark = true;
  wakeUntil = ms;
}

// ---------------------------------------------------------------- Zeichnen
int Tafel::visible(uint32_t now, const Departure** out, int max) const {
  const Board& b = boards[cur];
  const Stop&  s = stops[cur];
  int n = 0;
  for (int i = 0; i < b.n && n < max; i++) {
    const Departure& d = b.d[i];
    if (d.expected + GONE_S < now || (mode >= 0 && d.mode != mode) || !matches(d, s)) continue;
    if (cfg[P_UNREACH] && s.walk && d.expected < now + s.walk * 60u) continue;
    out[n++] = &d;
  }
  return n;
}

void Tafel::dest(Canvas& c, int x, int y, int w, const char* s, const Font& f, uint16_t col, uint32_t ms, bool strike) {
  char t[80];
  int tw = Canvas::width(s, f);
  if (tw > w && cfg[P_LONG]) {
    // 2,5 s stehen, nach links laufen, 2 s stehen, von vorn
    const int      extra = tw - w;
    const uint32_t run = uint32_t(extra) * 1000 / SCROLL_PPS, at = (ms - scrollAt) % (2500 + run + 2000);
    const int      dx = at < 2500 ? 0 : at < 2500 + run ? int((at - 2500) * SCROLL_PPS / 1000) : extra;
    c.text(x - dx, y, s, f, col);
    tw = w;
  } else {
    shorten(t, sizeof(t), s, f, w);
    tw = c.text(x, y, t, f, col);
  }
  if (strike) c.fill(x, y - f.cap / 2 - 1, tw < w ? tw : w, 2, col);
}

void Tafel::header(Canvas& c, uint32_t now, const char* title, bool chip) {
  const Theme& th = theme(cfg);
  const bool   en = cfg[P_LANG];
  c.fill(0, 0, LCD_W, HEAD_H, th.headBg);
  if (cfg[P_STYLE]) c.fill(0, HEAD_H - 1, LCD_W, 1, th.line);
  int right = LCD_W - 6;
  char clock[6] = "--:--";
  if (now) formatClock(now, clock);
  right -= Canvas::width(clock, FONT_B20);
  c.text(right, 20, clock, FONT_B20, th.headFg);
  right -= 8;

  const uint32_t at = stopN ? boards[cur].at : 0;
  char tag[48] = "";
  if (chip && at && now > at + STALE_S) {
    char age[24];
    ageText(age, sizeof(age), now - at, en);
    if (!net.online) snprintf(tag, sizeof(tag), "%s · %s", T("kein WLAN", "no Wi-Fi"), age);
    else snprintf(tag, sizeof(tag), "%s %s", T("Stand", "as of"), age);
  } else if (chip && !net.online) snprintf(tag, sizeof(tag), "%s", T("kein WLAN", "no Wi-Fi"));
  if (*tag) {
    right -= Canvas::width(tag, FONT_M13);
    c.text(right, 18, tag, FONT_M13, th.amber);
    right -= 8;
  }
  if (chip && mode >= 0) {
    const char* m = modeName(mode, en);
    const int   w = Canvas::width(m, FONT_M13) + 10;
    right -= w;
    c.round(right, 5, w, 16, 8, th.amber);
    c.text(right + 5, 18, m, FONT_M13, rgb(0x101013));
    right -= 8;
  }
  char t[56];
  shorten(t, sizeof(t), title, FONT_B20, right - 6);
  c.text(6, 20, t, FONT_B20, th.headFg);
}

static void badge(Canvas& c, int x, int y, int w, int h, const Departure& d, const Font& f, int r, uint16_t bg, int alpha) {
  LineColor lc = lineColor(d.line, d.mode);
  const bool two = lc.bg != lc.bg2;
  const bool frame = !strcmp(d.line, "S8");          // fast schwarz: feiner Rand, damit die Fläche nicht verschwindet
  if (alpha < 255) { lc.bg = mix(bg, lc.bg, alpha); lc.bg2 = mix(bg, lc.bg2, alpha); lc.fg = mix(bg, lc.fg, alpha); }
  if (frame) { c.round(x - 1, y - 1, w + 2, h + 2, r ? r + 1 : 0, lc.fg); }
  c.round(x, y, w, h, r, lc.bg);
  if (two) {                                         // untere Hälfte in der zweiten Farbe
    c.clip(x, y + h / 2, x + w, y + h);
    c.round(x, y, w, h, r, lc.bg2);
    c.unclip();
  }
  const Font* ff = &f;
  if (Canvas::width(d.line, *ff) > w - 4 && ff != &FONT_B16) ff = &FONT_B16;
  if (Canvas::width(d.line, *ff) > w - 4) ff = &FONT_M13;
  const int tw = Canvas::width(d.line, *ff);
  c.text(x + (w - tw) / 2, y + (h + ff->cap + 1) / 2, d.line, *ff, lc.fg);
}

// Aussehen 0 „Dunkelblau“: eine Zeile je Abfahrt wie auf dem Zugzielanzeiger
void Tafel::rowStation(Canvas& c, int y, int h, const Departure& d, uint32_t now, uint32_t ms, bool dim) {
  const Theme& th = theme(cfg);
  const bool   big = h > 32, en = cfg[P_LANG];
  const int    alpha = dim ? 95 : 255;
  auto col = [&](uint16_t v) { return dim ? mix(th.bg, v, alpha) : v; };
  const Font&  f = big ? FONT_M24 : FONT_M20;
  const int    base = y + (h + f.cap) / 2;
  c.fill(0, y, LCD_W, h, th.bg);
  c.fill(6, y + h - 1, LCD_W - 12, 1, th.line);

  const int bh = big ? 24 : 20;
  const int r  = d.mode == M_SBAHN ? bh / 2 : d.mode == M_UBAHN ? 0 : 4;
  badge(c, 7, y + (h - bh) / 2, 44, bh, d, big ? FONT_B20 : FONT_B16, r, th.bg, alpha);

  int right = LCD_W - 6;
  const int late = delayMin(d);
  char t[16];
  if (d.cancelled) {
    const char* s = T("Ausfall", "Cancelled");
    right -= Canvas::width(s, FONT_B20);
    c.text(right, base, s, FONT_B20, col(th.red));
  } else if (cfg[P_CLOCK]) {
    formatClock(d.planned, t);
    const int w = Canvas::width("00:00", f);
    if (late) {
      char l[8];
      snprintf(l, sizeof(l), "+%d", late);
      c.text(right - Canvas::width(l, FONT_B16), base, l, FONT_B16, col(th.red));
    }
    right -= 30;
    c.text(right - Canvas::width(t, f), base, t, f, col(th.fg));
    right -= w;
  } else {
    const int m = minutesLeft(d, now);
    char l[8] = "";
    if (late) snprintf(l, sizeof(l), "+%d", late);
    if (m == 0) {
      const char* s = T("jetzt", "now");
      const int   w = Canvas::width(s, FONT_B20);
      c.text(right - w, base, s, FONT_B20, col(th.fg));
      if (late) { c.text(right - w - 4 - Canvas::width(l, FONT_M13), base, l, FONT_M13, col(th.red)); }
      right -= late ? w + 4 + Canvas::width(l, FONT_M13) : w;
      if (right > LCD_W - 58) right = LCD_W - 58;
    } else {
      if (m < 100) snprintf(t, sizeof(t), "%d", m);
      else snprintf(t, sizeof(t), "%d:%02d", m / 60, m % 60);
      const char* unit = m < 100 ? "min" : "h";
      // Einheit rechts, darüber die Verspätung
      c.text(right - 20, late ? y + h / 2 + 11 : base, unit, FONT_M13, col(th.mute));
      if (late) c.text(right - 20, y + h / 2 - 1, l, FONT_B16, col(th.red));
      const Font& nf = big ? FONT_B28 : FONT_B20;
      const int   w  = Canvas::width(t, nf);
      c.text(right - 23 - w, y + (h + nf.cap) / 2, t, nf, col(th.fg));
      right -= 52 > 23 + w ? 52 : 23 + w;
    }
  }
  right -= 8;
  if (d.platform[0] && !d.cancelled) {
    const bool rail = d.mode == M_SBAHN || d.mode == M_UBAHN || d.mode == M_TRAIN;
    const char* k = rail ? (en ? "Pl. " : "Gl. ") : "Pos. ";
    const int wn = Canvas::width(d.platform, FONT_B16), wk = Canvas::width(k, FONT_M13);
    if (big) {                                       // übereinander, das spart Breite für das Ziel
      const int w = wn > wk ? wn : wk;
      c.text(right - w + (w - wk) / 2 + 1, y + h / 2 - 3, k, FONT_M13, col(th.mute));
      c.text(right - w + (w - wn) / 2, y + h / 2 + 12, d.platform, FONT_B16, col(th.fg));
      right -= w + 8;
    } else {
      c.text(right - wn, base, d.platform, FONT_B16, col(th.fg));
      c.text(right - wn - wk, base, k, FONT_M13, col(th.mute));
      right -= wn + wk + 8;
    }
  }
  const int x = 58;
  c.clip(x, HEAD_H, right, LCD_H);
  // Passt der volle Name nicht, ist eine Stufe kleiner besser lesbar als abgeschnitten
  const Font& df = big && Canvas::width(d.dest, f) > right - x ? FONT_M20 : f;
  dest(c, x, y + (h + df.cap) / 2, right - x, d.dest, df, col(d.cancelled ? th.mute : th.fg), ms, d.cancelled);
  c.clip(0, HEAD_H, LCD_W, LCD_H);
}

// Aussehen 1 „Schwarz“: Linie als Farbfläche in voller Höhe, darunter Uhrzeit und Gleis
void Tafel::rowBand(Canvas& c, int y, int h, const Departure& d, uint32_t now, uint32_t ms, bool dim) {
  const Theme& th = theme(cfg);
  const bool   big = h > 32;
  const int    alpha = dim ? 95 : 255;
  auto col = [&](uint16_t v) { return dim ? mix(th.bg, v, alpha) : v; };
  c.fill(0, y, LCD_W, h, th.bg);
  c.fill(54, y + h - 1, LCD_W - 54, 1, th.line);
  badge(c, 0, y + 1, 48, h - 2, d, big ? FONT_B20 : FONT_B16, 0, th.bg, alpha);

  const Font& f = big ? FONT_M20 : FONT_M16;
  const int   base1 = y + (big ? 17 : 12), base2 = y + h - (big ? 4 : 2), x = 56;
  int right = LCD_W - 6;
  const int late = delayMin(d);
  char t[24];
  if (d.cancelled) {
    const char* s = T("Ausfall", "Cancelled");
    right -= Canvas::width(s, FONT_B20);
    c.text(right, y + (h + FONT_B20.cap) / 2, s, FONT_B20, col(th.red));
  } else if (cfg[P_CLOCK]) {
    formatClock(d.expected, t);
    const Font& nf = big ? FONT_B28 : FONT_B20;
    right -= Canvas::width(t, nf);
    c.text(right, y + (h + nf.cap) / 2, t, nf, col(late ? th.red : th.fg));
  } else {
    const int m = minutesLeft(d, now);
    const Font& nf = m && big ? FONT_B28 : FONT_B20;
    const char* unit = nullptr;
    if (!m) snprintf(t, sizeof(t), "%s", T("jetzt", "now"));
    else if (m < 100) { snprintf(t, sizeof(t), "%d", m); unit = "min"; }
    else { snprintf(t, sizeof(t), "%d:%02d", m / 60, m % 60); unit = "h"; }
    const int b = y + (h + nf.cap) / 2;
    if (unit) { c.text(right - 20, b, unit, FONT_M13, col(th.mute)); right -= 23; }
    right -= Canvas::width(t, nf);
    c.text(right, b, t, nf, col(th.fg));
  }
  if (right > LCD_W - 58) right = LCD_W - 58;
  right -= 8;

  // zweite Zeile: geplante Zeit, Verspätung, Gleis
  int xx = x;
  formatClock(d.planned, t);
  xx += c.text(xx, base2, t, FONT_M13, col(th.mute));
  if (late) { snprintf(t, sizeof(t), " +%d", late); xx += c.text(xx, base2, t, FONT_M13, col(th.red)); }
  if (d.platform[0]) {
    const bool rail = d.mode == M_SBAHN || d.mode == M_UBAHN || d.mode == M_TRAIN;
    snprintf(t, sizeof(t), " · %s %s", rail ? T("Gleis", "Platform") : T("Pos.", "Pos."), d.platform);
    c.text(xx, base2, t, FONT_M13, col(th.mute));
  }
  c.clip(x, HEAD_H, right, LCD_H);
  dest(c, x, base1, right - x, d.dest, f, col(d.cancelled ? th.mute : th.fg), ms, d.cancelled);
  c.clip(0, HEAD_H, LCD_W, LCD_H);
}

void Tafel::message(Canvas& c, const char* title, const char* const* lines, int n, bool warn) {
  const Theme& th = theme(cfg);
  int y = HEAD_H + (LCD_H - HEAD_H - 24 - n * 21) / 2 + 17;
  c.text((LCD_W - Canvas::width(title, FONT_M24)) / 2, y, title, FONT_M24, warn ? th.amber : th.fg);
  for (int i = 0; i < n; i++) {
    y += i ? 21 : 27;
    char t[96];
    shorten(t, sizeof(t), lines[i], FONT_M16, LCD_W - 16);
    c.text((LCD_W - Canvas::width(t, FONT_M16)) / 2, y, t, FONT_M16, th.mute);
  }
}

void Tafel::info(Canvas& c) {
  const Theme& th = theme(cfg);
  int y = HEAD_H + 22;
  auto row = [&](const char* k, const char* v) {
    c.text(8, y, k, FONT_M16, th.mute);
    char t[72];
    shorten(t, sizeof(t), v, FONT_B16, LCD_W - 118);
    c.text(112, y, t, FONT_B16, th.fg);
    y += 21;
  };
  if (net.online) {
    row(T("Heimnetz", "Home Wi-Fi"), net.ssid);
    row(T("Adresse", "Address"), "mvv-abfahrt.local");
    row("IP", net.ip);
  }
  if (net.ap) {
    row(T("Setup-WLAN", "Setup Wi-Fi"), "MVV-Abfahrt");
    row(T("Passwort", "Password"), net.apPass[0] ? net.apPass : T("keins", "none"));
    row(T("Seite", "Page"), "http://192.168.4.1");
  }
  if (!net.online && !net.ap) row(T("WLAN", "Wi-Fi"), T("verbinde …", "connecting …"));
}

void Tafel::render(uint16_t* px, uint32_t now, uint32_t ms) {
  Canvas c(px);
  const Theme& th = theme(cfg);
  const float  dt = lastMs && ms - lastMs < 1000 ? float(ms - lastMs) : 1000.0f;
  lastMs = ms;
  if (infoOn && ms - infoAt > INFO_MS) infoOn = false;

  if (cfg[P_CYCLE] && stopN > 1 && !infoOn && ms - cycleAt >= uint32_t(cfg[P_CYCLE]) * 1000) {
    const int keep = mode;
    select((cur + 1) % stopN, ms);
    mode = keep;
  }

  c.fill(0, 0, LCD_W, LCD_H, th.bg);
  const Board* b = stopN ? &boards[cur] : nullptr;
  const bool   first = !net.online && net.ap && !(b && b->at);   // noch nicht eingerichtet
  if (infoOn || first) {
    header(c, now, T("WLAN", "Wi-Fi"), false);
    info(c);
    return;
  }
  const char* title = stopN ? stops[cur].name : T("Abfahrten", "Departures");
  if (!stopN) {
    header(c, now, title, false);
    if (!net.online) { message(c, T("Verbinde mit WLAN …", "Connecting to Wi-Fi …"), nullptr, 0, false); return; }
    const char* l[] = {T("Im Browser eine aussuchen:", "Pick one in your browser:"), "http://mvv-abfahrt.local", net.ip};
    message(c, T("Noch keine Haltestelle", "No stop yet"), l, 3, false);
    return;
  }

  const Departure* list[6];
  const int rows = cfg[P_ROWS], n = now ? visible(now, list, rows) : 0;
  if (n <= 0) {
    slideN = 0;
    header(c, now, title, b->at != 0);
    const bool stale = b->at && now > b->at + STALE_S;
    char age[24], l1[64];
    if (!net.online) {
      const char* l[] = {T("Verbindung wird gesucht.", "Trying to reconnect.")};
      message(c, T("Kein WLAN", "No Wi-Fi"), l, 1, true);
    } else if (!now) {
      message(c, T("Hole die Uhrzeit …", "Getting the time …"), nullptr, 0, false);
    } else if (stale || (!b->at && b->fault != Fault::None)) {
      const char* why = b->fault == Fault::Data   ? T("Der Server antwortet unverständlich.", "The server sent an unreadable answer.")
                      : b->fault == Fault::Server ? T("Der Server meldet einen Fehler.", "The server reports an error.")
                                                  : T("Der Server ist nicht erreichbar.", "The server cannot be reached.");
      if (b->at) {
        ageText(age, sizeof(age), now - b->at, cfg[P_LANG]);
        snprintf(l1, sizeof(l1), "%s %s", T("Letzte Daten:", "Last data:"), age);
      }
      const char* l[] = {why, l1};
      message(c, T("Keine Daten", "No data"), l, b->at ? 2 : 1, true);
    } else if (!b->at) {
      message(c, T("Lade Abfahrten …", "Loading departures …"), nullptr, 0, false);
    } else {
      const bool own = stops[cur].modes != ALL_MODES || stops[cur].lines[0] || stops[cur].dirs[0] || cfg[P_UNREACH];
      const char* l[] = {mode >= 0 ? T("Der Filter ist an, KEY schaltet weiter.", "A filter is on, KEY moves on.")
                                   : T("Deine Filter lassen nichts übrig.", "Your filters leave nothing.")};
      message(c, T("Gerade keine Abfahrten", "No departures right now"), l, mode >= 0 || own ? 1 : 0, false);
    }
    return;
  }

  // Zeilen gleiten an ihren neuen Platz, wenn oben eine Abfahrt wegfällt
  const int   h = (LCD_H - HEAD_H) / rows;
  const float k = 1 - expf(-dt / 130);
  Slide next[8];
  for (int i = 0; i < n; i++) {
    const uint32_t key = hashOf(*list[i]);
    const float    goal = float(HEAD_H + i * h);
    float y = slideN ? float(LCD_H) : goal;
    for (int j = 0; j < slideN; j++) if (slides[j].key == key) y = slides[j].y;
    y += (goal - y) * k;
    if (fabsf(goal - y) < 0.6f) y = goal;
    next[i] = {key, y};
  }
  slideN = n;
  memcpy(slides, next, sizeof(Slide) * size_t(n));
  c.clip(0, HEAD_H, LCD_W, LCD_H);
  for (int i = 0; i < n; i++) {
    const Departure& d = *list[i];
    const bool dim = stops[cur].walk && !d.cancelled && d.expected < now + stops[cur].walk * 60u;
    const int  y = int(next[i].y + 0.5f);
    if (cfg[P_STYLE]) rowBand(c, y, h, d, now, ms, dim); else rowStation(c, y, h, d, now, ms, dim);
  }
  c.unclip();
  header(c, now, title, true);
}
