// Tests am PC. Die Dateien in tests/data/ sind gekürzte echte Antworten vom 26.12.2026.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include "../emu/demo.h"
#include "../firmware/core/gunzip.h"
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

// Live-Fahrzeuge der Karte: Fahrten entdecken, Verläufe auswerten, Reihenfolge der Abfragen
static std::string iso(uint32_t t) { int y, m, d; civilFromUtc(t, y, m, d); char b[32]; snprintf(b, sizeof(b), "%04d-%02d-%02dT%02d:%02d:%02dZ", y, m, d, int(t % 86400 / 3600), int(t % 3600 / 60), int(t % 60)); return b; }
static void testLive() {
  static LiveTrip mem[LIVE_MAX];
  static char out[LIVE_JSON], url[512];
  static LiveTable t; t.attach(mem);
  const uint32_t now = utcFromCivil(2026, 12, 27, 12, 0, 0);
  auto event = [&](const char* line, const char* ref, int code, const char* dest, int cls, int inMin, int lateSec, const char* extra = "") {
    std::string s = "{\"departureTimePlanned\":\"" + iso(now + inMin * 60) + "\",";
    if (lateSec != 9999) s += "\"departureTimeEstimated\":\"" + iso(now + inMin * 60 + lateSec) + "\",";
    return s + extra + "\"transportation\":{\"id\":\"" + ref + "\",\"number\":\"" + line + "\",\"destination\":{\"name\":\"" + dest + "\"},\"product\":{\"class\":" + std::to_string(cls) +
           "},\"properties\":{\"tripCode\":" + std::to_string(code) + "}}}"; };
  auto board = [&](int node, const std::string& ev, uint32_t at) { const std::string j = "{\"version\":\"11\",\"stopEvents\":[" + ev + "]}"; return t.board({node, -1, at - 3600, false}, j.c_str(), j.size(), at, nullptr); };
  LiveTable::Job job;
  auto fg = [&](uint32_t at) { return t.next(job, at) && !job.back; };       // Arbeit für die offene Karte
  CHECK(!fg(now));                                          // keine Karte offen: keine Abfrage
  t.want(1 << LIVE_REGIO, "", "", now);
  CHECK(t.next(job, now) && LIVE_NODES[job.node].group == LIVE_REGIO && job.from == now - 3 * 3600);
  t.url(url, sizeof(url), job); CHECK(strstr(url, "name_dm=de:09162:100&") && strstr(url, "itdDate=20261227&itdTime=1000") && strstr(url, "inclMOT_16=1"));
  const int hbf = job.node, pasing = hbf + 1;
  CHECK(board(hbf, event("RB 6", "ddb:90RB6: :H:j27", 82, "Garmisch \\\"P\\\"", 13, 10, 240) + "," + event("RE 5", "ddb:90RE5: :H", 7, "Salzburg", 13, -20, -1) + "," +
              event("ICE 1", "x", 1, "Berlin", 0, 5, 0) + "," + event("618", "x", 1, "Berlin", 0, 5, 0) + "," + event("S8", "ddb:92", 3, "Herrsching", 1, 5, 0) + "," +
              event("RB 9", "ddb:9", 9, "Ulm", 13, 200, 0), now));
  CHECK(t.count() == 3 && !strcmp(t[0].line, "RB6") && t[0].count == 1 && t[0].p[0].delay == 4);   // ohne S-Bahn, Fernzugnummer und ferne Zukunft
  CHECK(!strcmp(t[1].line, "RE5") && t[1].count == 0);               // „Plan minus 1 Sekunde“ ist keine Messung
  CHECK(board(pasing, event("RB 6", "ddb:90RB6: :H:j27", 82, "Garmisch", 13, 17, 0, "\"realtimeStatus\":[\"TRIP_CANCELLED\"],"), now));
  CHECK(t.count() == 3 && t[0].cancelled && t[0].node == hbf);       // dieselbe Fahrt an zwei Knoten nur einmal
  for (int i = 0; i < 7; i++) { CHECK(t.next(job, now) && job.node >= 0); board(job.node, "", now); }
  { char one[16]; snprintf(one, sizeof(one), "0,%u", t[1].uid); t.want(1 << LIVE_REGIO, one, "", now); }
  CHECK(t.next(job, now) && job.trip == 1);                          // ohne Angabe: vor den kleineren Knoten
  t.want(1 << LIVE_REGIO, "", "", now + LIVE_WANT_S + 1);
  while (fg(now + LIVE_WANT_S + 1) && job.node >= 0) CHECK(board(job.node, "", now));
  CHECK(!fg(now + LIVE_WANT_S + 1));                        // Knoten bekannt, aber noch keine Fahrt im Bild
  char ids[32]; snprintf(ids, sizeof(ids), "0,%u,%u,77,x", t[1].uid, t[0].uid); t.want(1 << LIVE_REGIO, ids, "", now);
  CHECK(t.next(job, now) && job.trip == 1);                          // Reihenfolge der Karte
  t.url(url, sizeof(url), job); CHECK(strstr(url, "line=ddb:90RE5:%20:H&stopID=de:09162:100&tripCode=7&date=20261227&time=1240"));
  auto stop = [&](const char* kind, int inMin, int late) { return "{\"" + std::string(kind) + "TimePlanned\":\"" + iso(now + inMin * 60) + "\"" + (late == 99 ? "" : ",\"" + std::string(kind) + "TimeEstimated\":\"" + iso(now + (inMin + late) * 60) + "\"") + "}"; };
  auto trip = [&](const std::string& stops, uint32_t at, const char* st = "MONITORED") { const std::string j = "{\"version\":\"11\",\"leg\":{\"realtimeStatus\":[\"" + std::string(st) + "\"],\"stopSequence\":[" + stops + "]}}"; return t.trip(job, j.c_str(), j.size(), at, nullptr); };
  CHECK(trip(stop("departure", -30, 0) + "," + stop("departure", -20, 3) + "," + stop("departure", -5, 3) + "," + stop("departure", 5, 99) + "," + stop("arrival", 30, -1), now));
  const LiveTrip& re = t[1];
  CHECK(re.count == 3 && re.p[0].at == 0 && re.p[1].at == 10 && re.p[1].delay == 3 && re.p[2].at == 60 && re.p[2].delay == -1 && re.end == now + 1800);
  CHECK(trip(stop("departure", -30, 99) + "," + stop("arrival", 30, 99), now + 1900) && re.count == 3);   // nach der Ankunft: letzter Stand bleibt
  CHECK(trip(stop("departure", -30, 0) + "," + stop("departure", -20, 3) + "," + stop("arrival", 30, -1), now) && re.count == 3);
  CHECK(t.next(job, now) && job.trip == 0 && trip("", now) && t[0].fails == 1);
  { // Gleise: ohne Abschnitt, Wechsel markiert
    const LiveTable::Job keep = job; job.trip = 1;
    const auto at = [&](int inMin, const char* is, const char* plan) { return "{\"departureTimePlanned\":\"" + iso(now + inMin * 60) + "\",\"departureTimeEstimated\":\"" + iso(now + inMin * 60) + "\",\"properties\":{\"platformName\":\"" + is + "\",\"plannedPlatformName\":\"" + plan + "\"}}"; };
    const std::string before = stop("departure", -30, 0) + "," + stop("departure", -20, 3) + "," + stop("arrival", 30, -1);
    CHECK(trip(at(-30, "3", "3 A-B") + "," + at(-10, "26", "24") + "," + at(5, "Süd", "1") + "," + at(9, "5\\\"C", ""), now) && t[1].tracks == 3);
    CHECK(!t[1].track[0].changed && t[1].track[1].changed && !strcmp(t[1].track[1].name, "26") && t[1].track[1].at == 20);
    const size_t k = t.json(out, sizeof(out), 0, now + 1); JsonDocument d; CHECK(deserializeJson(d, out, k) == DeserializationError::Ok);
    SAME(d["d"][1][4].as<const char*>(), "0:3,20:26!,39:5");
    CHECK(trip(before, now) && t[1].tracks == 0); job = keep; }
  CHECK(!fg(now + 40));                                     // alles frisch
  t.want(1 << LIVE_REGIO, ids, "", now + 95); CHECK(t.next(job, now + 95) && job.back && board(job.node, "", now + 95));   // im Wechsel mit dem Hintergrund
  { LiveTable::Job b = job; b.back = true; t.board(b, "{\"version\":\"1\"}", 15, now + 95, nullptr); }
  CHECK(t.next(job, now + 95) && !job.back && job.trip == 1);            // leere Antwort: seltener fragen
  snprintf(ids, sizeof(ids), "%u", t[1].uid); t.want(1 << LIVE_REGIO, ids, "", now + 31); CHECK(t.next(job, now + 31) && job.trip == 1);   // angetippt: alle 30 s
  CHECK(!fg(now + 95 + LIVE_WANT_S + 1));                   // Karte zu
  size_t n = t.json(out, sizeof(out), 0, now + 32);
  JsonDocument doc; CHECK(deserializeJson(doc, out, n) == DeserializationError::Ok);
  CHECK(doc["k"].size() == LIVE_NODE_COUNT && doc["d"].size() == 3 && doc["d"][1][3].size() == 6 && doc["d"][1][2] == (now - 1800) / 60);
  SAME(doc["d"][0][8].as<const char*>(), "Garmisch \"P\"");
  for (const char* bad : {"", "<html>", "{}", "{\"version\":"}) { CHECK(!t.board({hbf, -1, now, false}, bad, strlen(bad), now, nullptr)); job.trip = 1; CHECK(!t.trip(job, bad, strlen(bad), now, nullptr)); }
  CHECK(t[1].count == 3);                                            // unlesbar: letzter Stand bleibt
  n = t.json(out, sizeof(out), t[1].uid, now + 32);                  // schon bekannte nur kurz und nur, wenn sie im Bild sind
  CHECK(deserializeJson(doc, out, n) == DeserializationError::Ok && doc["d"].size() == 2 && doc["d"][0].size() == 5 && doc["d"][1].size() == 9);
  n = t.json(out, sizeof(out), 99999, now + 32); CHECK(deserializeJson(doc, out, n) == DeserializationError::Ok && doc["d"][0].size() == 9);   // nach einem Neustart alles
  // Busse: nur gewünschte Knoten in der gewünschten Zeitspanne
  { char b[96]; const unsigned m = now / 60; snprintf(b, sizeof(b), "7:%u:%u,2:%u:%u,9999:1:2,4:x", m - 20, m + 5, m - 900, m + 900);
    t.want(1 << LIVE_BUS, "", b, now); const int A = LIVE_NODE_COUNT + 7, B = LIVE_NODE_COUNT + 2;
    CHECK(t.next(job, now) && job.node == A && job.from == now - 1200);
    t.url(url, sizeof(url), job); CHECK(strstr(url, "inclMOT_5=1&inclMOT_6=1&inclMOT_7=1") && strstr(url, "itdTime=1240"));
    CHECK(t.board(job, "{\"version\":\"1\",\"stopEvents\":[]}", 32, now, nullptr));
    CHECK(t.next(job, now) && job.node == B && job.from == now - 3 * 3600);
    CHECK(t.board(job, "{\"version\":\"1\",\"stopEvents\":[]}", 32, now, nullptr) && !fg(now));
    const int was = t.count(); const std::string j = "{\"version\":\"11\",\"stopEvents\":[" + event("X30", "mvv:1", 5, "Harras", 7, 3, 9999) + "," + event("54", "mvv:2", 5, "Münchner Freiheit", 5, 4, 120) + "," + event("19", "mvv:3", 5, "Pasing", 4, 4, 120) + "]}";
    CHECK(t.board({A, -1, now, false}, j.c_str(), j.size(), now, nullptr) && t.count() == was + 2 && t[was].count == 0 && t[was + 1].p[0].delay == 2);
    // dieselbe Fahrt an einem zweiten Knoten: eigener Eintrag, gemeinsamer Verlauf
    const std::string two = "{\"version\":\"11\",\"stopEvents\":[" + event("54", "mvv:2", 5, "Münchner Freiheit", 5, 9, 120) + "]}";
    CHECK(t.board({B, -1, now, false}, two.c_str(), two.size(), now, nullptr) && t.board({B, -1, now, false}, two.c_str(), two.size(), now, nullptr) && t.count() == was + 3 && t[was + 2].node == B);
    { const LiveTable::Job keep = job; job.trip = was + 1; CHECK(trip(stop("departure", -3, 5) + "," + stop("arrival", 20, 6), now)); job = keep; }
    CHECK(t[was + 2].askedAt == now && t[was + 2].count == 2 && t[was + 2].p[1].delay == 6 && t[was + 2].planned == now + 540 && t[was].askedAt == 0);
    const std::string three = "{\"version\":\"11\",\"stopEvents\":[" + event("54", "mvv:2", 5, "Münchner Freiheit", 5, 12, 120) + "]}";
    CHECK(t.board({B + 1, -1, now, false}, three.c_str(), three.size(), now, nullptr) && t[was + 3].count == 2 && t[was + 3].end == now + 1200);
    snprintf(b, sizeof(b), "0,%u", unsigned(t[was].uid)); t.want(1 << LIVE_BUS, b, "", now); CHECK(t.next(job, now) && job.trip == was);
    t.url(url, sizeof(url), job); CHECK(strstr(url, "line=mvv:1&stopID=de:")); }
  board(hbf, "", now + 5 * 3600); CHECK(t.count() == 0);             // längst angekommen
  t.want(1 << LIVE_REGIO, "", "", now);
  for (int k = 0; k < 70; k++) {                                     // voll: nichts läuft über, die Antwort bleibt gültig
    std::string ev; for (int i = 0; i < 60; i++) ev += (i ? "," : "") + event("RB12345678901", "ddb:90RB6: :H:j27", k * 60 + i, "Garmisch-Partenkirchen, sehr lang", 13, i, 600);
    CHECK(board(hbf, ev, now));
  }
  CHECK(t.count() == LIVE_MAX);
  std::string many; for (int i = 0; i < 70; i++) many += (i ? "," : "") + stop("departure", i, i % 7);
  for (int i = 0; i < LIVE_MAX; i++) { job.trip = i; CHECK(trip(many, now)); }
  CHECK(t[5].count == LIVE_POINTS);
  t.want(1 << LIVE_REGIO, "", "", now); n = t.json(out, sizeof(out), 0, now); CHECK(n < sizeof(out) && deserializeJson(doc, out, n) == DeserializationError::Ok);
  // Reihenfolge: U-Bahn, S-Bahn, Tram; danach die übrigen Karten im Hintergrund
  { static LiveTable u; static LiveTrip um[LIVE_MAX]; u.attach(um); u.want(1 << LIVE_S | 1 << LIVE_U | 1 << LIVE_TRAM, "", "", now);
    int seen[LIVE_GROUPS] = {}, at = 0; const char* none = "{\"version\":\"1\",\"stopEvents\":[]}";
    const auto step = [&](uint32_t when) { CHECK(u.next(job, when) && job.node >= 0); const int g = job.node < LIVE_NODE_COUNT ? LIVE_NODES[job.node].group : int(LIVE_BUS); if (!seen[g]) seen[g] = ++at; const bool back = job.back; CHECK(u.board(job, none, strlen(none), when, nullptr)); return back; };
    for (int i = 0; i < 11; i++) CHECK(!step(now));
    CHECK(seen[LIVE_U] == 1 && seen[LIVE_S] == 2 && seen[LIVE_TRAM] == 3);
    for (int i = 0; i < 20; i++) CHECK(step(now + 300));             // Karte inzwischen zu: Regio
    CHECK(seen[LIVE_REGIO] == 4 && !seen[LIVE_BUS] && step(now + 300) && seen[LIVE_BUS] == 5);
    const std::string j = "{\"version\":\"11\",\"stopEvents\":[" + event("54", "mvv:54", 5, "Giesing", 5, 3, 9999) + "," + event("230", "mvv:230", 5, "Ismaning", 6, 3, 9999) + "]}";
    CHECK(u.board({LIVE_NODE_COUNT, -1, now, true}, j.c_str(), j.size(), now, nullptr) && u.count() == 2);
    while (u.next(job, now) && job.node >= 0) u.board(job, none, strlen(none), now, nullptr);
    CHECK(job.trip == 0 && job.back && !strcmp(u[0].line, "54"));    // Umland nicht im Hintergrund
    u.trip(job, "{\"version\":\"1\"}", 15, now, nullptr); CHECK(!u.next(job, now));
    CHECK(!u.next(job, now + LIVE_BACK_S + 1)); }                    // lange zu: Ruhe
  t.want(1 << LIVE_U, "", "", now + 60); CHECK(t.board({3, -1, now, false}, ("{\"version\":\"11\",\"stopEvents\":[" + event("U6", "swm:010U6", 1, "Garching", 2, 3, 0) + "]}").c_str(), strlen(("{\"version\":\"11\",\"stopEvents\":[" + event("U6", "swm:010U6", 1, "Garching", 2, 3, 0) + "]}").c_str()), now + 60, nullptr));
  CHECK(t.count() == 1 && !strcmp(t[0].line, "U6"));                // voll mit Regio, gezeigt wird die U-Bahn: Platz machen
  for (int i = 0; i < LIVE_NODE_COUNT; i++) CHECK(validStopId(LIVE_NODES[i].id));
}

static void testGunzip() {
  const std::string z = load("efa_freising.json.gz"), j = load("efa_freising.json");
  static uint8_t out[64 * 1024];
  const auto run = [&](const std::string& s, size_t max) { return gunzip(reinterpret_cast<const uint8_t*>(s.data()), s.size(), out, max); };
  CHECK(run(z, sizeof(out)) == int(j.size()) && !memcmp(out, j.data(), j.size()));
  CHECK(run(z, j.size() - 1) == -1 && run(j, sizeof(out)) == -1 && run("", sizeof(out)) == -1);     // zu lang, nicht gepackt, leer
  for (size_t n = 0; n < z.size(); n += 7) CHECK(run(z.substr(0, n), sizeof(out)) == -1);           // abgeschnitten
}

int main() {
  testTime(); testEfa(); testMvg(); testFind(); testFilter(); testShorten(); testBoard(); testLive(); testGunzip();
  printf("%d Prüfungen, %d Fehler\n", checks, failed);
  return failed != 0;
}
