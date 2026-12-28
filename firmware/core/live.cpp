#include "live.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "live_bus.h"
#include "zeit.h"

// Ausgesucht nach Fahrplan (tools: Fahrzeit der Linien, die hier vorbeikommen): S 99,8 %, U 99,8 %, Tram 99,8 %, Regio 99 %
const LiveNode LIVE_NODES[LIVE_NODE_COUNT] = {
  {"de:09162:8", "Donnersbergerbrücke", LIVE_S},  {"de:09174:6850", "Dachau Stadt", LIVE_S},   {"de:09162:1150", "Heimeranplatz", LIVE_S},
  {"de:09162:50", "Sendlinger Tor", LIVE_U},      {"de:09162:6", "Hauptbahnhof (U, Tram)", LIVE_U},
  {"de:09162:1", "Karlsplatz (Stachus)", LIVE_TRAM}, {"de:09162:88", "Wörthstraße", LIVE_TRAM}, {"de:09162:11", "Leonrodplatz", LIVE_TRAM},
  {"de:09162:1516", "Ammerseestraße", LIVE_TRAM}, {"de:09162:502", "Domagkstraße", LIVE_TRAM}, {"de:09162:650", "Effnerplatz", LIVE_TRAM},
  {"de:09162:100", "München Hbf", LIVE_REGIO},    {"de:09162:10", "Pasing", LIVE_REGIO},       {"de:09261:64", "Landshut Hbf", LIVE_REGIO},
  {"de:09182:43227", "Holzkirchen", LIVE_REGIO},  {"de:09183:6530", "Mühldorf", LIVE_REGIO},   {"de:09163:9", "Rosenheim", LIVE_REGIO},
  {"de:09161:9000", "Ingolstadt Hbf", LIVE_REGIO}, {"de:09561:11000", "Ansbach", LIVE_REGIO},  {"de:09275:4100", "Pocking", LIVE_REGIO},
  {"de:09187:90024", "Edling", LIVE_REGIO},       {"de:09761:400", "Augsburg-Oberhausen", LIVE_REGIO}, {"de:09172:42293", "Freilassing", LIVE_REGIO},
  {"de:09776:1860", "Hergatz", LIVE_REGIO},       {"de:09564:510", "Nürnberg Hbf", LIVE_REGIO}, {"de:09187:90045", "Vachendorf", LIVE_REGIO},
  {"de:09178:2830", "Langenbach", LIVE_REGIO},    {"de:09190:90040", "Bernried", LIVE_REGIO},  {"de:09362:11090", "Regensburg Hbf", LIVE_REGIO},
  {"de:09177:9955", "Dorfen", LIVE_REGIO},        {"de:09577:16200", "Treuchtlingen", LIVE_REGIO},
};
// Je Verkehrsmittel: Klassen im Server, so weit zurück und voraus wird gesucht (Minuten)
static const struct { const char* means; uint16_t back, ahead; } GROUP[LIVE_GROUPS] = {
  {"&inclMOT_1=1", 75, 65}, {"&inclMOT_2=1&inclMOT_3=1", 45, 35}, {"&inclMOT_4=1", 60, 50},
  {"&inclMOT_0=1&inclMOT_13=1&inclMOT_14=1&inclMOT_15=1&inclMOT_16=1", 180, 75},
  {"&inclMOT_5=1&inclMOT_6=1&inclMOT_7=1", 180, 45},
};
constexpr int LIVE_MAIN = 18;                                // bis hierher (Ingolstadt) kommen die Knoten immer zuerst
static int groupOf(int cls) { return cls == 1 ? LIVE_S : cls == 2 || cls == 3 ? LIVE_U : cls == 4 ? LIVE_TRAM : cls == 0 || (cls >= 13 && cls <= 16) ? LIVE_REGIO : cls >= 5 && cls <= 7 ? LIVE_BUS : -1; }
static_assert(sizeof(LIVE_BUS_IDS) / sizeof(*LIVE_BUS_IDS) <= LIVE_BUS_NODES, "LIVE_BUS_NODES vergrößern");
static int groupOfNode(int i) { return i < LIVE_NODE_COUNT ? LIVE_NODES[i].group : uint8_t(LIVE_BUS); }
static const char* idOf(int i) { return i < LIVE_NODE_COUNT ? LIVE_NODES[i].id : LIVE_BUS_IDS[i - LIVE_NODE_COUNT]; }

#define EFA "https://efa.mvv-muenchen.de/ng/"

void LiveTable::want(uint8_t groups, const char* uids, const char* buses, uint32_t now) {
  openAt_ = now;
  for (int g = 0; g < LIVE_GROUPS; g++) if (groups >> g & 1) groupAt_[g] = now;
  uint16_t rank = 0;
  for (const char* p = uids ? uids : ""; *p;) {
    char* e;
    const uint32_t u = uint32_t(strtoul(p, &e, 10));
    if (e == p) break;
    for (int i = 0; i < n_; i++) if (t_[i].uid == u) { t_[i].wantedAt = now; t_[i].rank = rank; break; }
    rank++;                                      // die erste Stelle gehört der angetippten Fahrt, 0 = keine
    p = *e == ',' ? e + 1 : e;
  }
  rank = 0;
  for (const char* p = buses ? buses : ""; *p;) {
    char* e;
    const long i = strtol(p, &e, 10);
    if (e == p || *e != ':') break;
    uint32_t from = uint32_t(strtoul(e + 1, &e, 10)) * 60;
    if (*e != ':') break;
    uint32_t to = uint32_t(strtoul(e + 1, &e, 10)) * 60;
    p = *e == ',' ? e + 1 : e;
    if (i < 0 || i >= int(sizeof(LIVE_BUS_IDS) / sizeof(*LIVE_BUS_IDS))) continue;
    const uint32_t first = now - GROUP[LIVE_BUS].back * 60, last = now + GROUP[LIVE_BUS].ahead * 60;
    if (from < first) from = first;
    if (to > last) to = last;
    if (from > to) continue;
    auto& b = bus_[i];
    uint32_t& until = until_[LIVE_NODE_COUNT + i];
    if (!until || from < b.since || from > until + 1800) { b.since = from; until = from; }      // Lücke: neu anfangen
    b.to = to;
    b.at = now;
    b.rank = rank++;
  }
}

constexpr uint8_t ORDER[LIVE_GROUPS] = {LIVE_U, LIVE_S, LIVE_REGIO, LIVE_TRAM, LIVE_BUS};
constexpr int BACK_NODES = 40;                               // so viele Knoten der Busse auch im Hintergrund: Sie decken fast alle Münchner Linien ab
// Im Hintergrund kennt das Board nur die Abfahrt am Knoten: Fahrten von so viel früher bis so viel später sind wohl unterwegs (Minuten)
static const struct { uint8_t before, after; } NEAR[LIVE_GROUPS] = {{35, 35}, {25, 15}, {30, 30}, {60, 45}, {25, 20}};

// Von selbst live sind nur Münchner Busse: 50 bis 199, zweistelliger ExpressBus, Nachtbus (wie wanted in karte.html)
static bool cityBus(const char* l) {
  if (*l == 'N') return true;
  if (*l == 'X') return strlen(l) == 3;
  const int n = atoi(l);
  return n >= 50 && n < 200 && l[strlen(l) - 1] <= '9';
}

bool LiveTable::running(const LiveTrip& t, int g, uint32_t now) const {
  if (g == LIVE_BUS && !cityBus(t.line)) return false;
  if (t.end) return t.base <= now + 300 && now <= t.end + (t.count && t.p[t.count - 1].delay > 0 ? t.p[t.count - 1].delay * 60 : 0);
  return t.planned + NEAR[g].before * 60 >= now && t.planned <= now + NEAR[g].after * 60;
}

int LiveTable::nodeFor(int g, bool back, bool minor, uint32_t now, uint32_t& from) const {
  if (g != LIVE_BUS) {
    for (int i = 0; i < LIVE_NODE_COUNT; i++) {
      if (LIVE_NODES[i].group != g || until_[i] > now + (GROUP[g].ahead - 12) * 60) continue;
      if (!minor && i >= LIVE_MAIN) return -1;
      const uint32_t first = now - GROUP[g].back * 60;
      from = until_[i] > first ? until_[i] : first;
      return i;
    }
    return -1;
  }
  int found = -1;
  for (int i = 0, best = 1 << 30; i < LIVE_BUS_NODES; i++) {
    const auto& b = bus_[i];
    const uint32_t until = until_[LIVE_NODE_COUNT + i];
    if (back) {
      if (i >= BACK_NODES || until > now + 300) continue;
      const uint32_t first = now - 40 * 60;
      from = until > first ? until : first;
      return LIVE_NODE_COUNT + i;
    }
    if (!b.at || now - b.at > LIVE_WANT_S || until >= b.to || b.rank >= best) continue;
    best = b.rank;
    from = until;
    found = LIVE_NODE_COUNT + i;
  }
  return found;
}

bool LiveTable::next(Job& job, uint32_t now) const {
  job = {-1, -1, 0, false};
  if (!openAt_ || now - openAt_ > LIVE_BACK_S) return false;
  // Ein Durchgang: je Art die dringendste Fahrt im Bild (ohne Angabe, dann vorläufig), die älteste zum Auffrischen und eine für den Hintergrund
  int empty[LIVE_GROUPS], rough[LIVE_GROUPS], back[LIVE_GROUPS], old = -1, backOld = -1;
  uint32_t age = 0, backAge = 0;
  for (int g = 0; g < LIVE_GROUPS; g++) empty[g] = rough[g] = back[g] = -1;
  for (int i = 0; i < n_; i++) {
    const LiveTrip& t = t_[i];
    const uint32_t a = t.askedAt ? now - t.askedAt : 0;
    if (t.fails && a < 300u * t.fails) continue;
    const int g = groupOfNode(t.node);
    if (t.wantedAt && now - t.wantedAt <= LIVE_WANT_S) {
      if (!t.rank && (!t.askedAt || a >= 30)) { job.trip = i; return true; }                 // die angetippte
      if (!t.askedAt) { int& x = t.count ? rough[g] : empty[g]; if (x < 0 || t.rank < t_[x].rank) x = i; }
      else if (a >= LIVE_FRESH_S && a > age) { age = a; old = i; }
    } else if (running(t, g, now)) {
      if (!t.askedAt) { if (back[g] < 0) back[g] = i; }
      else if (a >= LIVE_BACK_FRESH_S && a > backAge) { backAge = a; backOld = i; }
    }
  }
  const auto shown = [&](int g) { return groupAt_[g] && now - groupAt_[g] <= LIVE_WANT_S; };
  for (const uint8_t g : ORDER) if (shown(g)) {
    job.node = nodeFor(g, false, false, now, job.from);
    if (job.node >= 0 && !(g == LIVE_BUS && boardLast_ && empty[g] >= 0)) return true;        // Busse: im Wechsel mit ihren Fahrten
    job.node = -1;
    if (empty[g] >= 0) { job.trip = empty[g]; return true; }
    job.node = nodeFor(g, false, true, now, job.from);
    if (job.node >= 0) return true;
  }
  for (const uint8_t g : ORDER) if (rough[g] >= 0) { job.trip = rough[g]; return true; }
  if (old >= 0 && backLast_) { job.trip = old; return true; }
  job.back = true;
  // zuerst die anderen Karten, dann von der zuletzt offenen, was außerhalb des Bildes liegt
  for (const bool same : {false, true}) for (const uint8_t g : ORDER) if ((groupAt_[g] && groupAt_[g] == openAt_) == same) {
    job.node = nodeFor(g, true, true, now, job.from);
    if (job.node >= 0) return true;
    if (back[g] >= 0) { job.trip = back[g]; return true; }
  }
  job.back = false;
  job.trip = old >= 0 ? old : backOld;
  return job.trip >= 0;
}

static size_t encode(char* out, size_t size, const char* s) {
  static const char HEX_[] = "0123456789ABCDEF";
  size_t n = 0;
  for (; *s && n + 4 < size; s++) {
    const uint8_t c = uint8_t(*s);
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ':' || c == '-' || c == '.' || c == '_') out[n++] = char(c);
    else { out[n++] = '%'; out[n++] = HEX_[c >> 4]; out[n++] = HEX_[c & 15]; }
  }
  out[n] = 0;
  return n;
}

void LiveTable::url(char* out, size_t size, const Job& job) const {
  const uint32_t at = job.node >= 0 ? job.from : t_[job.trip].planned, local = at + localOffset(at);
  int y, m, d;
  civilFromUtc(local, y, m, d);
  char when[40];
  const int h = int(local % 86400 / 3600), mi = int(local % 3600 / 60);
  if (job.node >= 0) {
    const int g = groupOfNode(job.node);
    snprintf(when, sizeof(when), "&itdDate=%04d%02d%02d&itdTime=%02d%02d", y, m, d, h, mi);
    snprintf(out, size, EFA "XML_DM_REQUEST?outputFormat=rapidJSON&version=10.4.18.18&type_dm=stop&name_dm=%s&mode=direct&useRealtime=1&limit=%d%s"
             "&includedMeans=checkbox%s", idOf(job.node), g == LIVE_REGIO ? 50 : 80, when, GROUP[g].means);
    return;
  }
  const LiveTrip& t = t_[job.trip];
  char ref[sizeof(t.ref) * 3];
  encode(ref, sizeof(ref), t.ref);
  // ohne version: damit bliebe die Antwort leer
  snprintf(when, sizeof(when), "&date=%04d%02d%02d&time=%02d%02d", y, m, d, h, mi);
  snprintf(out, size, EFA "XML_TRIPSTOPTIMES_REQUEST?outputFormat=rapidJSON&line=%s&stopID=%s&tripCode=%ld%s&tStOTType=ALL&useRealtime=1",
           ref, idOf(t.node), long(t.code), when);
}

// "3 A-B", "3A-B", "26" -> "3", "3", "26": ohne den Abschnitt am Bahnsteig
static void trackName(char (&out)[5], const char* in) {
  size_t n = 0;
  while (in && in[n] && in[n] != ' ' && !(in[n] >= 'A' && in[n] <= 'Z') && uint8_t(in[n]) < 0x80 && in[n] != '"' && in[n] != ',' && in[n] != '!' && in[n] != '\\' && n < sizeof(out) - 1) { out[n] = in[n]; n++; }
  out[n] = 0;
}

static int minutes(uint32_t expected, uint32_t planned) {
  const int32_t s = int32_t(expected) - int32_t(planned);
  const int32_t m = (s >= 0 ? s + 30 : s - 30) / 60;
  return m > 999 ? 999 : m < -99 ? -99 : m;
}
static bool cancelled(JsonVariant status) {
  for (JsonVariant s : status.as<JsonArray>()) {
    const char* x = s | "";
    if (strstr(x, "CANCEL") && !strstr(x, "NOT_CANCEL")) return true;
  }
  return false;
}

void LiveTable::prune(uint32_t now) {
  int k = 0;
  for (int i = 0; i < n_; i++) {
    const LiveTrip& t = t_[i];
    const int late = t.count && t.p[t.count - 1].delay > 0 ? t.p[t.count - 1].delay : 0;
    const uint32_t end = t.end ? t.end + late * 60 + 600 : t.planned + (groupOfNode(t.node) >= LIVE_REGIO ? 4 * 3600 : 5400);
    if (end >= now) move(k++, i);
  }
  n_ = k;
}

void LiveTable::drop(uint32_t now) {
  // Zuerst Busse, nach denen niemand fragt und die am Knoten längst vorbei sind
  int k = 0;
  for (int i = 0; i < n_; i++) if (groupOfNode(t_[i].node) != LIVE_BUS || (t_[i].wantedAt && now - t_[i].wantedAt < 300) || t_[i].planned + 1200 > now) move(k++, i);
  n_ = k;
  if (n_ < LIVE_MAX) return;
  const auto shown = [&](int g) { return groupAt_[g] && now - groupAt_[g] <= LIVE_WANT_S; };
  for (int i = k = 0; i < n_; i++) if (shown(groupOfNode(t_[i].node))) move(k++, i);
  n_ = k;
  for (int i = 0; i < NODES; i++) if (!shown(groupOfNode(i))) until_[i] = 0;
}

bool LiveTable::same(int a, int b) const {
  const LiveTrip &x = t_[a], &y = t_[b];
  return key_[a] == key_[b] && x.code == y.code && !strcmp(x.ref, y.ref) && (x.planned > y.planned ? x.planned - y.planned : y.planned - x.planned) < 12 * 3600;
}

void LiveTable::copyRun(int to, int from) {
  LiveTrip& x = t_[to];
  const LiveTrip& y = t_[from];
  x.cancelled = y.cancelled; x.base = y.base; x.end = y.end; x.askedAt = y.askedAt; x.fails = y.fails;
  x.count = y.count; x.tracks = y.tracks;
  memcpy(x.p, y.p, sizeof(x.p));
  memcpy(x.track, y.track, sizeof(x.track));
}

bool LiveTable::board(const Job& job, const char* json, size_t len, uint32_t now, JsonAlloc* mem) {
  JsonDocument filter;
  JsonObject e = filter["stopEvents"].add<JsonObject>();
  e["isCancelled"] = e["realtimeStatus"] = e["departureTimePlanned"] = e["departureTimeEstimated"] = true;
  JsonObject t = e["transportation"].to<JsonObject>();
  t["id"] = t["number"] = t["destination"]["name"] = t["product"]["class"] = t["properties"]["tripCode"] = true;
  filter["version"] = true;
  JsonDocument doc = mem ? JsonDocument(mem) : JsonDocument();
  if (!t_ || deserializeJson(doc, json, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(20)) != DeserializationError::Ok
      || !doc["version"].is<const char*>()) return false;
  prune(now);
  boardLast_ = true;
  backLast_ = job.back;
  if (job.node >= LIVE_NODE_COUNT && !until_[job.node]) bus_[job.node - LIVE_NODE_COUNT].since = job.from;
  const int g = groupOfNode(job.node);
  const uint32_t horizon = now + GROUP[g].ahead * 60;
  uint32_t last = 0;
  for (JsonObject ev : doc["stopEvents"].as<JsonArray>()) {
    JsonObject tr = ev["transportation"];
    const uint32_t planned = parseIso(ev["departureTimePlanned"]), expected = parseIso(ev["departureTimeEstimated"]);
    const char* ref = tr["id"] | "";
    const char* number = tr["number"] | "";
    if (!planned) continue;
    if (planned > last) last = planned;
    if (planned > horizon || groupOf(tr["product"]["class"] | -1) != g || !*ref || strlen(ref) >= sizeof(LiveTrip::ref) || !tr["properties"]["tripCode"].is<int32_t>()) continue;
    if (g == LIVE_REGIO && *number >= '0' && *number <= '9') continue;       // Fernzüge fahren auf der Karte nicht
    const int32_t code = tr["properties"]["tripCode"];
    uint32_t key = uint32_t(code);
    for (const char* p = ref; *p; p++) key = key * 31 + uint8_t(*p);
    // Dieselbe Fahrt kennt vielleicht schon ein anderer Knoten. Busse stehen trotzdem je Knoten in der Tabelle, denn die Karte sucht sie
    // an einem bestimmten; den Fahrtverlauf teilen sich die Einträge
    int j = 0;
    while (j < n_ && !((g != LIVE_BUS || t_[j].node == job.node) && key_[j] == key && t_[j].code == code && !strcmp(t_[j].ref, ref) && (planned > t_[j].planned ? planned - t_[j].planned : t_[j].planned - planned) < 12 * 3600)) j++;
    const bool fresh = j == n_;
    if (fresh) {
      // Voll: was gerade keiner sehen will, macht Platz
      if (n_ >= LIVE_MAX) drop(now);
      if (n_ >= LIVE_MAX) continue;
      j = n_++;                                  // drop kann die Tabelle verkürzt haben
      key_[j] = key;
      LiveTrip& x = t_[j];
      memset(&x, 0, sizeof(x));
      copyText(x.ref, sizeof(x.ref), ref);
      copyText(x.dest, sizeof(x.dest), tr["destination"]["name"] | "");
      size_t k = 0;
      for (const char* p = number; *p && k < sizeof(x.line) - 1; p++) if (*p != ' ') x.line[k++] = *p;
      x.code = code;
      x.planned = x.base = planned;
      x.node = uint16_t(job.node);
      x.uid = ++uid_;
      if (g == LIVE_BUS) for (int i = 0; i < j; i++) if (t_[i].askedAt && same(i, j)) { copyRun(j, i); break; }
    }
    LiveTrip& x = t_[j];
    x.cancelled = (ev["isCancelled"] | false) || cancelled(ev["realtimeStatus"]);
    // Vorläufig, bis der Fahrtverlauf da ist. Nach der planmäßigen Abfahrt steht hier pauschal „Plan minus 1 Sekunde“, das ist keine Messung
    if (!x.askedAt && x.node == job.node && expected && (planned > now || expected > planned)) { x.p[0] = {0, int16_t(minutes(expected, planned))}; x.count = 1; }
  }
  // Die nächste Abfrage schließt hier an. Kommt nichts mehr, später noch einmal nachsehen
  until_[job.node] = !last || last > horizon ? horizon : last > job.from + 59 ? last : job.from + 60;
  return true;
}

bool LiveTable::trip(const Job& job, const char* json, size_t len, uint32_t now, JsonAlloc* mem) {
  LiveTrip& t = t_[job.trip];
  JsonDocument filter;
  filter["version"] = filter["leg"]["realtimeStatus"] = true;
  JsonObject s = filter["leg"]["stopSequence"].add<JsonObject>();
  s["departureTimePlanned"] = s["departureTimeEstimated"] = s["arrivalTimePlanned"] = s["arrivalTimeEstimated"] = true;
  s["properties"]["platformName"] = s["properties"]["plannedPlatformName"] = true;
  JsonDocument doc = mem ? JsonDocument(mem) : JsonDocument();
  t.askedAt = now;
  boardLast_ = false;
  backLast_ = job.back;
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(20)) != DeserializationError::Ok
      || !doc["version"].is<const char*>()) return false;
  JsonArray stops = doc["leg"]["stopSequence"];
  const auto share = [&] { if (groupOfNode(t.node) == LIVE_BUS) for (int i = 0; i < n_; i++) if (i != job.trip && same(i, job.trip)) copyRun(i, job.trip); };
  if (!stops.size()) { if (t.fails < 6) t.fails++; share(); return true; }
  t.fails = 0;
  const uint8_t before = t.count;
  const uint32_t base = t.base;
  bool any = false;
  t.cancelled = cancelled(doc["leg"]["realtimeStatus"]);
  uint32_t first = 0;
  const int group = groupOfNode(t.node);
  t.tracks = 0;
  for (JsonObject x : stops) {
    uint32_t p = parseIso(x["departureTimePlanned"]), e = parseIso(x["departureTimeEstimated"]);
    if (!p) p = parseIso(x["arrivalTimePlanned"]);
    if (!e || !x["departureTimePlanned"].is<const char*>()) { e = parseIso(x["arrivalTimeEstimated"]); if (e && x["arrivalTimePlanned"].is<const char*>()) p = parseIso(x["arrivalTimePlanned"]); }
    if (!p) continue;
    if (!first) t.base = first = p;
    t.end = p;
    if ((group == LIVE_REGIO || group == LIVE_S) && t.tracks < LIVE_TRACKS) {
      LiveTrack k = {int16_t((p - first) / 60), "", false};
      char plan[5];
      trackName(k.name, x["properties"]["platformName"] | "");
      trackName(plan, x["properties"]["plannedPlatformName"] | "");
      k.changed = k.name[0] && plan[0] && strcmp(k.name, plan);
      if (k.name[0] && (k.changed || group == LIVE_REGIO)) t.track[t.tracks++] = k;
    }
    if (!e) continue;                            // ohne Angabe gilt die Verspätung des Halts davor
    if (!any) { any = true; t.count = 0; }
    const int16_t d = int16_t(minutes(e, p));
    if (t.count && t.p[t.count - 1].delay == d) continue;
    if (t.count == LIVE_POINTS) { t.p[t.count - 1].delay = d; continue; }
    t.p[t.count++] = {int16_t((p - first) / 60), d};
  }
  // Nach der Ankunft löscht der Server seine Angaben: den letzten Stand behalten, ein Verspäteter ist noch unterwegs
  if (!any) { if (now >= t.end) { t.count = before; t.base = base; } else t.count = 0; }
  share();
  return true;
}

static size_t quoted(char* out, const char* s) {             // höchstens doppelt so lang wie s, plus 2
  size_t n = 0;
  out[n++] = '"';
  for (; *s; s++) {
    if (uint8_t(*s) < 0x20) continue;
    if (*s == '"' || *s == '\\') out[n++] = '\\';
    out[n++] = *s;
  }
  out[n++] = '"';
  return n;
}

size_t LiveTable::json(char* out, size_t size, uint32_t since, uint32_t now) const {
  if (size < 4096) return 0;                                 // allein der Kopf braucht rund 700 Zeichen
  size_t n = size_t(snprintf(out, size, "{\"t\":%lu,\"u\":%lu,\"k\":[", (unsigned long)now, (unsigned long)uid_));
  if (since > uid_) since = 0;                               // Karte kennt noch Fahrten von vor einem Neustart
  for (int i = 0; i < LIVE_NODE_COUNT; i++) { if (i) out[n++] = ','; n += quoted(out + n, LIVE_NODES[i].name); }
  n += size_t(snprintf(out + n, size - n, "],\"d\":["));
  bool first = true;
  for (int i = 0; i < n_ && n + 200 + LIVE_POINTS * 12 + LIVE_TRACKS * 12 < size; i++) {
    const LiveTrip& t = t_[i];
    const int g = groupOfNode(t.node);
    const bool full = t.uid > since;
    if (!groupAt_[g] || now - groupAt_[g] > LIVE_WANT_S || (!full && (!t.wantedAt || now - t.wantedAt > LIVE_WANT_S))) continue;
    n += size_t(snprintf(out + n, size - n, "%s[%lu,%d,%lu,[", first ? "" : ",", (unsigned long)t.uid, t.cancelled ? 1 : 0, (unsigned long)(t.base / 60)));
    first = false;
    for (int k = 0; k < t.count; k++) n += size_t(snprintf(out + n, size - n, "%s%d,%d", k ? "," : "", t.p[k].at, t.p[k].delay));
    n += size_t(snprintf(out + n, size - n, "],\""));
    for (int k = 0; k < t.tracks; k++) n += size_t(snprintf(out + n, size - n, "%s%d:%s%s", k ? "," : "", t.track[k].at, t.track[k].name, t.track[k].changed ? "!" : ""));
    out[n++] = '"';
    if (full) {
      out[n++] = ',';
      n += quoted(out + n, t.line);
      n += size_t(snprintf(out + n, size - n, ",%u,%lu,", t.node, (unsigned long)(t.planned / 60)));
      n += quoted(out + n, t.dest);
    }
    out[n++] = ']';
  }
  n += size_t(snprintf(out + n, size - n, "]}"));
  return n;
}
