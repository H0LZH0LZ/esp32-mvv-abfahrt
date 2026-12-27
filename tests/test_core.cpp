// Tests am PC. Die Dateien in tests/data/ sind gekürzte echte Antworten vom 26.12.2026.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include "../emu/demo.h"
#include "../firmware/core/live.h"
#include "../firmware/core/parse.h"
#include "../firmware/core/tafel.h"
#include "../firmware/core/zeit.h"

static int failed = 0, checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FEHLER %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)
#define SAME(a, b) do { checks++; if (std::string(a) != std::string(b)) { failed++; printf("FEHLER %s:%d  \"%s\" statt \"%s\"\n", __FILE__, __LINE__, std::string(a).c_str(), std::string(b).c_str()); } } while (0)

static std::string load(const char* f) {
  std::ifstream in(std::string("tests/data/") + f);
  std::stringstream s; s << in.rdbuf();
  if (s.str().empty()) { printf("FEHLER %s fehlt\n", f); failed++; }
  return s.str();
}
static Departure dep[MAX_DEPS];
static int efa(const std::string& j) { return SOURCES[0].depParse(j.c_str(), j.size(), dep, MAX_DEPS, nullptr); }
static int mvg(const std::string& j) { return SOURCES[1].depParse(j.c_str(), j.size(), dep, MAX_DEPS, nullptr); }
static std::string clock(uint32_t t) { char b[6]; formatClock(t, b); return b; }
static const Departure* find(int n, const char* line) {
  for (int i = 0; i < n; i++) if (!strcmp(dep[i].line, line)) return &dep[i];
  static const Departure none = {}; printf("FEHLER Linie %s fehlt\n", line); failed++; return &none;
}
// eine Abfahrt als EFA-Antwort
static std::string event(const std::string& fields) {
  return "{\"version\":\"10\",\"stopEvents\":[{" + fields + ",\"transportation\":{\"number\":\"S1\",\"product\":{\"class\":1},"
         "\"destination\":{\"name\":\"Höllriegelskreuth ü. Großhesselohe\"}}}]}";
}

static void testTime() {
  CHECK(parseIso("1971-01-01T00:00:00Z") == 31536000u);
  CHECK(parseIso("2026-12-25T23:29:00Z") == 1798241340u);
  CHECK(parseIso("2026-12-26T00:29:00+01:00") == parseIso("2026-12-25T23:29:00Z"));
  CHECK(parseIso("2026-12-25T22:29:00.123-01:00") == parseIso("2026-12-25T23:29:00Z"));
  for (const char* bad : {"", "x", "2026-13-01T00:00:00Z", "2026-12-25", "2026-12-25T2:29:00Z"}) CHECK(parseIso(bad) == 0);
  CHECK(parseIso(nullptr) == 0);
  SAME(clock(parseIso("2026-12-25T23:29:00Z")), "00:29");           // Mitternacht
  // Sommerzeit 2026: 29. März 01:00 UTC bis 25. Oktober 01:00 UTC
  SAME(clock(parseIso("2026-03-29T00:59:00Z")), "01:59");
  SAME(clock(parseIso("2026-03-29T01:00:00Z")), "03:00");
  SAME(clock(parseIso("2026-10-25T00:59:00Z")), "02:59");
  SAME(clock(parseIso("2026-10-25T01:00:00Z")), "02:00");
  SAME(clock(parseIso("2027-03-28T01:00:00Z")), "03:00");
  SAME(clock(parseIso("2024-03-31T01:00:00Z")), "03:00");           // der 31. ist selbst Sonntag
  SAME(clock(parseIso("2028-02-29T12:00:00Z")), "13:00");
}

static void testEfa() {
  int n = efa(load("efa_pasing.json"));
  CHECK(n == 8);
  for (int i = 1; i < n; i++) CHECK(dep[i - 1].expected <= dep[i].expected);   // nach tatsächlicher Zeit
  const Departure* d = find(n, "RB6");
  CHECK(d->mode == M_TRAIN && d->realtime && d->expected - d->planned == 14 * 60);
  SAME(d->platform, "3");
  d = find(n, "S3"); CHECK(d->mode == M_SBAHN); SAME(d->platform, "8"); SAME(d->dest, "Mammendorf");
  d = find(n, "56"); CHECK(d->mode == M_BUS); SAME(d->platform, "13"); SAME(d->dest, "Fürstenried West");
  d = find(n, "ICE618"); CHECK(d->mode == M_TRAIN); SAME(d->platform, "10");
  n = efa(load("efa_hauptbahnhof.json"));
  d = find(n, "U4"); CHECK(d->mode == M_UBAHN); SAME(d->platform, "2");          // nicht die interne Nummer 56
  d = find(n, "17"); CHECK(d->mode == M_TRAM); SAME(d->platform, "");
  n = efa(load("efa_freising.json"));
  SAME(find(n, "RE25")->dest, "München Hbf");                        // "RE 25" ohne Leerzeichen
  n = efa(load("efa_mobile_ohne_echtzeit.json"));                    // fehlende Echtzeit
  CHECK(n == 6);
  for (int i = 0; i < n; i++) CHECK(!dep[i].realtime && !dep[i].cancelled && dep[i].expected == dep[i].planned);
  // Ausfall: beide bekannten Schreibweisen, Zeit bleibt die geplante
  const std::string t = "\"departureTimePlanned\":\"2026-12-25T23:58:00Z\",\"departureTimeEstimated\":\"2026-12-26T00:03:00Z\"";
  CHECK(efa(event("\"isCancelled\":true," + t)) == 1 && dep[0].cancelled && dep[0].expected == dep[0].planned);
  CHECK(efa(event("\"realtimeStatus\":[\"MONITORED\",\"TRIP_CANCELLED\"]," + t)) == 1 && dep[0].cancelled);
  CHECK(efa(event("\"realtimeStatus\":[\"MONITORED\"]," + t)) == 1 && !dep[0].cancelled);
  SAME(dep[0].dest, "Höllriegelskreuth ü. Großhesselohe");           // Umlaute
  SAME(clock(dep[0].planned), "00:58"); CHECK(dep[0].expected - dep[0].planned == 300);
  // keine Abfahrten, unbrauchbare Antworten
  CHECK(efa("{\"version\":\"10\",\"locations\":[]}") == 0);
  CHECK(efa("{\"version\":\"10\",\"stopEvents\":null}") == 0);
  for (const char* bad : {"", "<html>Wartung</html>", "[]", "{}", "{\"error\":1}"}) CHECK(efa(bad) == -1);
  std::string half = load("efa_freising.json"); half.resize(half.size() / 2); CHECK(efa(half) == -1);
  CHECK(efa("{\"version\":\"10\",\"stopEvents\":[{},{\"departureTimePlanned\":5},7]}") == 0);
}

static void testMvg() {
  int n = mvg(load("mvg_marienplatz.json"));
  CHECK(n == 8);
  const Departure* d = find(n, "S1");
  CHECK(d->realtime && d->mode == M_SBAHN && d->expected - d->planned == 120); SAME(d->platform, "1");
  CHECK(!find(n, "U3")->realtime); CHECK(find(n, "52")->mode == M_BUS);
  CHECK(mvg("[]") == 0); CHECK(mvg("{\"message\":\"x\"}") == -1); CHECK(mvg("") == -1);
}

static void testFind() {
  FoundStop f[MAX_FOUND_STOPS];
  std::string j = load("efa_suche.json");
  CHECK(SOURCES[0].findParse(j.c_str(), j.size(), f, MAX_FOUND_STOPS, nullptr) == 5);
  SAME(f[0].id, "de:09184:2590"); SAME(f[0].name, "Gräfelfing"); SAME(f[0].place, "Gräfelfing");
  CHECK(SOURCES[0].findParse(j.c_str(), j.size(), f, 2, nullptr) == 2); SAME(f[0].id, "de:09184:2590");
  j = load("mvg_suche.json");
  CHECK(SOURCES[1].findParse(j.c_str(), j.size(), f, MAX_FOUND_STOPS, nullptr) >= 3); SAME(f[0].id, "de:09162:2");
  j = "[{\"type\":\"STATION\",\"globalId\":\"de:09162:5\",\"place\":\"München\",\"name\":\"München, Ostbahnhof\"}]";
  CHECK(SOURCES[1].findParse(j.c_str(), j.size(), f, MAX_FOUND_STOPS, nullptr) == 1); SAME(f[0].name, "Ostbahnhof");
  char u[400];
  SOURCES[0].findUrl(u, sizeof(u), "Gräfel&limit=9 1"); CHECK(strstr(u, "name_sf=Gr%C3%A4fel%26limit%3D9%201"));
  SOURCES[0].depUrl(u, sizeof(u), "de:09162:2", 20); CHECK(strstr(u, "/ng/") && strstr(u, "place_dm=&") && strstr(u, "name_dm=de:09162:2&"));
  CHECK(validStopId("de:09162:2")); CHECK(!validStopId("a&b=c")); CHECK(!validStopId("")); CHECK(!validStopId("de:09162:2 ")); 
}

static void testFilter() {
  Departure d = {}; strcpy(d.line, "S1"); strcpy(d.dest, "Flughafen MÜNCHEN"); d.mode = M_SBAHN;
  Stop s = {"x", "x", ALL_MODES, "", "", 0};
  CHECK(matches(d, s));
  s.modes = 1 << M_BUS; CHECK(!matches(d, s)); s.modes = ALL_MODES;
  auto line = [&](const char* t) { strcpy(s.lines, t); return matches(d, s); };
  CHECK(line("s1, S8")); CHECK(!line("S8")); CHECK(!line("S")); CHECK(!line("S11")); CHECK(line("-S8")); CHECK(!line("-S1"));
  CHECK(!line("S1,-S1")); CHECK(line(" , ,")); CHECK(line(""));
  auto dir = [&](const char* t) { strcpy(s.dirs, t); return matches(d, s); };
  CHECK(dir("Freising, münchen")); CHECK(dir("flug")); CHECK(!dir("Freising")); CHECK(dir(" ; "));
}

static void testShorten() {
  char o[64];
  auto w = [](const char* s) { return Canvas::width(s, FONT_M20); };
  shorten(o, sizeof(o), "Harras", FONT_M20, 200); SAME(o, "Harras");
  shorten(o, sizeof(o), "Karlsplatz (Stachus)", FONT_M20, w("Karlsplatz") + 2); SAME(o, "Karlsplatz");
  shorten(o, sizeof(o), "Olympia-Einkaufszentrum", FONT_M20, w("Olympia-EKZ") + 2); SAME(o, "Olympia-EKZ");
  shorten(o, sizeof(o), "Kleine Wies ü. Seniorenzentrum", FONT_M20, w("Kleine Wies") + 5); SAME(o, "Kleine Wies");
  for (int px = 20; px < 220; px += 3) {
    shorten(o, sizeof(o), "Höllriegelskreuth, Übergrößenträgerstraße äöü", FONT_M20, px);
    CHECK(w(o) <= px);
    for (const char* p = o; *p; p++) CHECK(uint8_t(*p) != 0xC3 || (uint8_t(p[1]) & 0xC0) == 0x80);   // kein halbes Zeichen
  }
}

static uint16_t px[LCD_W * LCD_H], px2[LCD_W * LCD_H];
static void testBoard() {
  static Tafel t;
  const uint32_t now = parseIso("2026-12-25T22:50:00Z");             // 23:50 Ortszeit
  Stop s[3] = {{"a", "A", ALL_MODES, "", "", 0}, {"b", "B", ALL_MODES, "", "", 0}, {"c", "C", ALL_MODES, "", "", 0}};
  uint32_t ms = 1000;
  t.net.online = true;
  t.setStops(s, 3);
  auto add = [&](const char* id, int n) { t.setDepartures(id, dep, demoDepartures(id, now, dep, n), now); };
  add("a", 5); add("b", 7);
  CHECK(t.count(0) == 5 && t.count(1) == 7 && t.fetchedAt(2) == 0);
  // Reihenfolge ändern, eine löschen, eine neue: Abfahrten bleiben bei ihrer Haltestelle
  Stop r[3] = {s[1], {"d", "D", ALL_MODES, "", "", 0}, s[0]};
  t.select(1, ms); t.setStops(r, 3);
  CHECK(t.count(0) == 7 && t.count(1) == 0 && t.count(2) == 5 && t.current() == 0 && t.stopCount() == 3);
  t.setStops(r, 1); CHECK(t.stopCount() == 1 && t.count(0) == 7); t.setStops(s, 3); CHECK(t.count(1) == 7 && t.count(0) == 0 && t.count(2) == 0);
  Stop many[9]; for (int i = 0; i < 9; i++) { many[i] = s[0]; many[i].id[0] = char('m' + i); }
  t.setStops(many, 9); CHECK(t.stopCount() == 8); t.setStops(s, 3);

  // Tasten: Haltestelle, Filter, dunkel; der erste Druck danach weckt nur
  t.select(0, ms); t.bootShort(now, ms); CHECK(t.current() == 1);
  add("b", 40);
  t.keyShort(now, ms); CHECK(t.filter() == M_UBAHN);                 // S-Bahn gibt es dort nicht
  t.keyShort(now, ms); CHECK(t.filter() == M_TRAM); t.keyShort(now, ms); CHECK(t.filter() == M_BUS); t.keyShort(now, ms); CHECK(t.filter() == -1);
  t.keyLong(now, ms); CHECK(t.brightness(now, ms) == 0);
  t.bootShort(now, ms); CHECK(t.current() == 1 && t.brightness(now, ms) == 80);

  // Nacht über Mitternacht: 23:00 bis 5:30
  t.cfg.set(P_NIGHT, 1); ms = 100000;
  CHECK(t.brightness(now, ms) == 0); CHECK(t.brightness(now + 5 * 3600, ms) == 0);
  CHECK(t.brightness(now - 3600, ms) == 80); CHECK(t.brightness(now + 6 * 3600, ms) == 80); CHECK(t.brightness(0, ms) == 80);
  t.keyShort(now, ms); CHECK(t.filter() == -1 && t.brightness(now, ms + 59000) == 80 && t.brightness(now, ms + 61000) == 0);
  t.cfg.set(P_NIGHT_LIGHT, 10); CHECK(t.brightness(now, ms + 61000) == 10);
  t.cfg.set(P_NIGHT, 0);

  // automatischer Wechsel
  t.cfg.set(P_CYCLE, 3); CHECK(t.cfg[P_CYCLE] == 15);
  t.select(0, ms); t.render(px, now, ms + 14000); CHECK(t.current() == 0); t.render(px, now, ms + 15001); CHECK(t.current() == 1);
  t.cfg.set(P_CYCLE, 0);

  // lange Ziele laufen: das Bild ändert sich, mit „kürzen“ steht es
  t.cfg.set(P_LONG, 0);
  // Minuten zählen ohne neue Daten weiter; nach der Abfahrt rückt die Tafel nach
  t.select(1, ms); t.render(px, now, ms += 5000); t.render(px2, now, ms += 5000); CHECK(!memcmp(px, px2, sizeof(px)));
  t.render(px2, now + 60, ms += 5000); CHECK(memcmp(px, px2, sizeof(px)));

  // alle Darstellungen in allen Lagen, auch mit überlangen Texten: der Sanitizer meldet Fehler
  Departure x[4] = {};
  for (int i = 0; i < 4; i++) { memset(x[i].line, 'W', 11); memset(x[i].dest, 'M', 63); memset(x[i].platform, '8', 5); x[i].mode = uint8_t(i); x[i].planned = now; x[i].expected = now + 60000u * i; x[i].realtime = true; }
  x[1].cancelled = true;
  Stop big = {}; memset(big.id, 'z', 31); memset(big.name, 'W', 47); big.modes = ALL_MODES; big.walk = 5;
  t.setStops(&big, 1); t.setDepartures(big.id, x, 4, now);
  for (int m = 0; m < 32; m++) {
    t.cfg.set(P_STYLE, m & 1); t.cfg.set(P_ROWS, 4 + (m >> 1 & 1));
    t.cfg.set(P_CLOCK, m >> 2 & 1); t.cfg.set(P_LONG, m >> 3 & 1); t.cfg.set(P_LANG, m >> 4 & 1);
    for (uint32_t k : {0u, 100u, 400000u, 9000000u}) { t.net.online = k != 100; t.render(px, now + k, ms += 700); }
    t.render(px, 0, ms += 10);
  }
  CHECK(true);
}

// Live-Regiozüge der Karte: Verspätungen sammeln, ersetzen, vergessen
static void testLive() {
  static LiveTrain mem[LIVE_MAX];
  static char out[LIVE_JSON];
  LiveTable t; t.attach(mem);
  const uint32_t now = utcFromCivil(2026, 12, 27, 12, 0, 0);
  auto train = [&](const char* line, const char* dest, int inMin, int late, bool real = true) {
    Departure d = {}; strcpy(d.line, line); strcpy(d.dest, dest); d.mode = M_TRAIN; d.realtime = real;
    d.planned = now + inMin * 60; d.expected = d.planned + late * 60; return d; };
  Departure a[] = {train("RB6", "München \"Hbf\"", 5, 7), train("RB6", "Mittenwald", 5, 0), train("RE5", "Salzburg Hbf", 9, 0, false)};
  t.update(1, a, 3, now);
  CHECK(t.count() == 2);                                             // ohne Echtzeit nicht merken, Gegenrichtung getrennt halten
  a[0].expected = a[0].planned + 12 * 60; a[1].cancelled = true;
  t.update(1, a, 2, now + 60);
  CHECK(t.count() == 2 && t[0].delay == 12 && t[1].cancelled);       // neuer Stand ersetzt den alten
  a[0].expected = a[0].planned - 90; t.update(1, a, 1, now); CHECK(t[0].delay == -2);
  a[0].mode = M_SBAHN; t.update(2, a, 1, now); CHECK(t.count() == 2);
  a[0].mode = M_TRAIN; a[0].expected = a[0].planned + 9 * 60; t.update(1, a, 1, now);
  a[0].expected = a[0].planned - 1; t.update(1, a, 1, a[0].planned + 60); CHECK(t[0].delay == 9);    // „Plan minus 1 Sekunde“ ist keine Messung
  a[0].expected = a[0].planned + 11 * 60; t.update(1, a, 1, a[0].planned + 60); CHECK(t[0].delay == 11);
  Departure b[] = {train("RE1", "Nürnberg Hbf", 20, 4)}; t.update(4, b, 1, now); CHECK(t.count() == 3);
  b[0].realtime = false; b[0].expected = b[0].planned; t.update(4, b, 1, now); CHECK(t.count() == 2);  // Echtzeit weggefallen
  t.update(1, a, 0, now);
  const size_t n = t.json(out, sizeof(out), now + 30);
  JsonDocument doc; CHECK(deserializeJson(doc, out, n) == DeserializationError::Ok);
  CHECK(doc["k"].size() == LIVE_NODE_COUNT && doc["a"][1] == 30 && doc["a"][0] == -1 && doc["d"].size() == 2);
  SAME(doc["d"][0][5].as<const char*>(), "München \"Hbf\"");
  CHECK(doc["d"][0][2] == now + 300 && doc["d"][1][4] == 1);
  Departure none[1]; t.update(3, none, 0, now + 4 * 3600); CHECK(t.count() == 0);
  static Departure many[LIVE_DEPS];                                  // voll: nichts läuft über, die Antwort bleibt gültig
  for (int k = 0; k < 20; k++) {
    for (int i = 0; i < LIVE_DEPS; i++) many[i] = train("RB12345678", "Garmisch-Partenkirchen, sehr lang", k * 60 + i, i);
    t.update(k % LIVE_NODE_COUNT, many, LIVE_DEPS, now);
  }
  CHECK(t.count() == LIVE_MAX && t.json(out, sizeof(out), now) < sizeof(out));
  CHECK(deserializeJson(doc, out) == DeserializationError::Ok);
  char url[512]; liveUrl(url, sizeof(url), 0, utcFromCivil(2026, 12, 31, 23, 5, 0));   // 0:05 Ortszeit an Neujahr, 30 min früher
  CHECK(strstr(url, "itdDate=20261231&itdTime=2335") && strlen(url) < 400);
  liveUrl(url, sizeof(url), 0, utcFromCivil(2027, 2, 28, 23, 45, 0)); CHECK(strstr(url, "itdDate=20270301&itdTime=0015"));
  for (int i = 0; i < LIVE_NODE_COUNT; i++) CHECK(validStopId(LIVE_NODES[i].id));
}

int main() {
  testTime(); testEfa(); testMvg(); testFind(); testFilter(); testShorten(); testBoard(); testLive();
  printf("%d Prüfungen, %d Fehler\n", checks, failed);
  return failed != 0;
}
