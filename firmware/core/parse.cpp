#include "parse.h"
#include <stdio.h>
#include <string.h>
#include "zeit.h"

void copyText(char* out, size_t size, const char* in) {
  if (!in) in = "";
  size_t n = strlen(in);
  if (n >= size) {
    n = size - 1;
    while (n && (uint8_t(in[n]) & 0xC0) == 0x80) n--;
  }
  memcpy(out, in, n);
  out[n] = 0;
}

bool validStopId(const char* id) {
  const size_t n = strlen(id);
  if (n < 3 || n >= sizeof(Stop::id)) return false;
  for (const char* p = id; *p; p++)
    if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == ':' || *p == '-' || *p == '_')) return false;
  return true;
}

static void urlEncode(char* out, size_t size, const char* in) {
  size_t n = 0;
  for (; *in && n + 4 < size; in++) {
    const uint8_t c = uint8_t(*in);
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) out[n++] = char(c);
    else n += size_t(snprintf(out + n, size - n, "%%%02X", c));
  }
  out[n] = 0;
}

// "RE 25" -> "RE25"
static void setLine(char (&out)[12], const char* in) {
  char t[32];
  size_t n = 0;
  for (; in && *in && n < sizeof(t) - 1; in++) if (*in != ' ') t[n++] = *in;
  t[n] = 0;
  copyText(out, sizeof(out), t);
}

static void insertSorted(Departure* out, int& n, int max, const Departure& d) {
  int i = n < max ? n++ : max;
  if (i == max) {
    if (out[max - 1].expected <= d.expected) return;
    i = max - 1;
  }
  for (; i > 0 && out[i - 1].expected > d.expected; i--) out[i] = out[i - 1];
  out[i] = d;
}

// ---------------------------------------------------------------- MVV-Fahrplanauskunft (EFA)
// Unter /ng/ kommt Echtzeit und die Antwort in etwa 1 s. Unter /mobile/ dauerte es im Dezember 2026
// rund 14 s, und die Echtzeit fehlte.
#define EFA "https://efa.mvv-muenchen.de/ng/"

static void efaDepUrl(char* out, size_t size, const char* id, int limit) {
  snprintf(out, size, EFA "XML_DM_REQUEST?outputFormat=rapidJSON&version=10.4.18.18&place_dm=&placeState_dm="
           "&type_dm=stop&name_dm=%s&mode=direct&useRealtime=1&limit=%d", id, limit);
}

static uint8_t efaMode(int cls) {
  switch (cls) {
    case 1: return M_SBAHN;
    case 2: case 3: return M_UBAHN;
    case 4: return M_TRAM;
    case 0: case 13: case 14: case 15: case 16: return M_TRAIN;
    default: return M_BUS;      // Stadt-, Regional- und Expressbus, Ruftaxi, Ersatzverkehr
  }
}

// "U-Bahn Gleis 2", "U1/7 Gleis 4 Ri ...", "Pos. 6", "Bstg. 5", "3" -> "2", "4", "6", "5", "3"
// platform allein ist nur bei der Bahn das Gleis, sonst eine interne Nummer (U-Bahn: 51)
static void setPlatform(char (&out)[6], const char* name, const char* platform, uint8_t mode) {
  out[0] = 0;
  const bool rail = mode == M_SBAHN || mode == M_TRAIN;
  const char* p = nullptr;
  if (name && *name) {
    static const char* const WORDS[] = {"Gleis ", "Gl.", "Pos. ", "Bstg. ", "Steig "};
    for (const char* w : WORDS) if (const char* f = strstr(name, w)) { p = f + strlen(w); break; }
    if (!p && strlen(name) <= 4) p = name;
  }
  if (!p && rail) p = platform;
  if (!p) return;
  while (*p == ' ') p++;
  size_t n = 0;
  while (p[n] && p[n] != ' ' && n < sizeof(out) - 1 && uint8_t(p[n]) < 0x80) { out[n] = p[n]; n++; }
  out[n] = 0;
}

static int efaDepParse(const char* json, size_t len, Departure* out, int max, JsonAlloc* mem) {
  JsonDocument filter;
  JsonObject e = filter["stopEvents"].add<JsonObject>();
  e["isCancelled"] = e["realtimeStatus"] = e["departureTimePlanned"] = e["departureTimeEstimated"] = true;
  e["location"]["properties"]["platform"] = e["location"]["properties"]["platformName"] = true;
  JsonObject t = e["transportation"].to<JsonObject>();
  t["number"] = t["disassembledName"] = t["name"] = t["destination"]["name"] = t["product"]["class"] = true;
  filter["version"] = true;

  JsonDocument doc = mem ? JsonDocument(mem) : JsonDocument();
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter),
                      DeserializationOption::NestingLimit(20)) != DeserializationError::Ok) return -1;
  if (!doc["version"].is<const char*>()) return -1;    // gültiges JSON, aber keine EFA-Antwort

  int n = 0;
  for (JsonObject ev : doc["stopEvents"].as<JsonArray>()) {
    Departure d = {};
    JsonObject tr = ev["transportation"];
    d.planned = parseIso(ev["departureTimePlanned"]);
    d.mode    = efaMode(tr["product"]["class"] | 5);
    const char* number = tr["number"] | (tr["disassembledName"] | "");
    setLine(d.line, number);
    // Fernzüge haben nur eine Nummer ("618"); der volle Name lautet "ICE 618 InterCityExpress"
    const char* full = tr["name"] | "";
    const char* at = strstr(full, number);
    if (d.mode == M_TRAIN && *number >= '0' && *number <= '9' && at && at > full && at - full < 5) {
      char t[16];
      snprintf(t, sizeof(t), "%.*s%s", int(at - full), full, number);
      setLine(d.line, t);
    }
    if (!d.planned || !d.line[0]) continue;
    copyText(d.dest, sizeof(d.dest), tr["destination"]["name"] | "");
    d.cancelled = ev["isCancelled"] | false;
    for (JsonVariant s : ev["realtimeStatus"].as<JsonArray>()) {
      const char* x = s | "";
      if (strstr(x, "CANCEL") && !strstr(x, "NOT_CANCEL")) d.cancelled = true;
    }
    d.expected = parseIso(ev["departureTimeEstimated"]);
    d.realtime = d.expected != 0;
    if (!d.expected || d.cancelled) d.expected = d.planned;
    JsonObject loc = ev["location"]["properties"];
    setPlatform(d.platform, loc["platformName"], loc["platform"], d.mode);
    insertSorted(out, n, max, d);
  }
  return n;
}

static void efaFindUrl(char* out, size_t size, const char* query) {
  char q[160];
  urlEncode(q, sizeof(q), query);
  snprintf(out, size, EFA "XML_STOPFINDER_REQUEST?outputFormat=rapidJSON&version=10.4.18.18&type_sf=any"
           "&anyObjFilter_sf=2&coordOutputFormat=WGS84%%5Bdd.ddddd%%5D&name_sf=%s", q);
}

static int efaFindParse(const char* json, size_t len, FoundStop* out, int max, JsonAlloc* mem) {
  JsonDocument filter;
  JsonObject f = filter["locations"].add<JsonObject>();
  f["id"] = f["name"] = f["disassembledName"] = f["type"] = f["matchQuality"] = f["parent"]["name"] = true;
  filter["version"] = true;
  JsonDocument doc = mem ? JsonDocument(mem) : JsonDocument();
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter),
                      DeserializationOption::NestingLimit(20)) != DeserializationError::Ok) return -1;
  if (!doc["version"].is<const char*>()) return -1;
  int n = 0, quality[MAX_FOUND_STOPS];
  if (max > MAX_FOUND_STOPS) max = MAX_FOUND_STOPS;
  for (JsonObject l : doc["locations"].as<JsonArray>()) {
    const char* id = l["id"] | "";
    if (strcmp(l["type"] | "", "stop") || !validStopId(id)) continue;
    const int q = l["matchQuality"] | 0;
    int i = n;                                       // beste Treffer zuerst
    while (i > 0 && quality[i - 1] < q) i--;
    if (i >= max) continue;
    if (n < max) n++;
    for (int k = n - 1; k > i; k--) { out[k] = out[k - 1]; quality[k] = quality[k - 1]; }
    quality[i] = q;
    copyText(out[i].id, sizeof(out[i].id), id);
    copyText(out[i].name, sizeof(out[i].name), l["disassembledName"] | (l["name"] | ""));
    copyText(out[i].place, sizeof(out[i].place), l["parent"]["name"] | "");
  }
  return n;
}

// ---------------------------------------------------------------- MVG (interne Schnittstelle, nur Reserve)
#define MVG "https://www.mvg.de/api/bgw-pt/v3/"

static void mvgDepUrl(char* out, size_t size, const char* id, int limit) {
  snprintf(out, size, MVG "departures?globalId=%s&limit=%d", id, limit);
}

static uint8_t mvgMode(const char* t) {
  return !strcmp(t, "SBAHN") ? M_SBAHN : !strcmp(t, "UBAHN") ? M_UBAHN : !strcmp(t, "TRAM") ? M_TRAM :
         !strcmp(t, "BAHN") ? M_TRAIN : M_BUS;
}

static int mvgDepParse(const char* json, size_t len, Departure* out, int max, JsonAlloc* mem) {
  JsonDocument filter;
  JsonObject f = filter.add<JsonObject>();
  for (const char* k : {"plannedDepartureTime", "realtimeDepartureTime", "realtime", "transportType", "label",
                        "destination", "cancelled", "platform", "stopPositionNumber"}) f[k] = true;
  JsonDocument doc = mem ? JsonDocument(mem) : JsonDocument();
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter)) != DeserializationError::Ok ||
      !doc.is<JsonArray>()) return -1;
  int n = 0;
  for (JsonObject e : doc.as<JsonArray>()) {
    Departure d = {};
    d.planned = uint32_t((e["plannedDepartureTime"] | int64_t(0)) / 1000);
    setLine(d.line, e["label"] | "");
    if (!d.planned || !d.line[0]) continue;
    d.mode = mvgMode(e["transportType"] | "");
    copyText(d.dest, sizeof(d.dest), e["destination"] | "");
    d.cancelled = e["cancelled"] | false;
    d.realtime  = e["realtime"] | false;
    d.expected  = uint32_t((e["realtimeDepartureTime"] | int64_t(0)) / 1000);
    if (!d.realtime || !d.expected || d.cancelled) d.expected = d.planned;
    const int p = e["platform"] | (e["stopPositionNumber"] | 0);
    if (p > 0 && p < 1000) snprintf(d.platform, sizeof(d.platform), "%d", p);
    insertSorted(out, n, max, d);
  }
  return n;
}

static void mvgFindUrl(char* out, size_t size, const char* query) {
  char q[160];
  urlEncode(q, sizeof(q), query);
  snprintf(out, size, MVG "locations?query=%s", q);
}

static int mvgFindParse(const char* json, size_t len, FoundStop* out, int max, JsonAlloc* mem) {
  JsonDocument filter;
  JsonObject f = filter.add<JsonObject>();
  f["type"] = f["globalId"] = f["name"] = f["place"] = true;
  JsonDocument doc = mem ? JsonDocument(mem) : JsonDocument();
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter)) != DeserializationError::Ok ||
      !doc.is<JsonArray>()) return -1;
  int n = 0;
  for (JsonObject l : doc.as<JsonArray>()) {
    const char* id = l["globalId"] | "";
    if (n >= max || strcmp(l["type"] | "", "STATION") || !validStopId(id)) continue;
    copyText(out[n].id, sizeof(out[n].id), id);
    copyText(out[n].place, sizeof(out[n].place), l["place"] | "");
    const char* name = l["name"] | "";
    const size_t k = strlen(out[n].place);           // "München, Ostbahnhof" -> "Ostbahnhof"
    if (k && !strncmp(name, out[n].place, k) && name[k] == ',' && name[k + 1] == ' ') name += k + 2;
    copyText(out[n].name, sizeof(out[n].name), name);
    n++;
  }
  return n;
}

const Source SOURCES[] = {
  {"MVV", efaDepUrl, efaDepParse, efaFindUrl, efaFindParse},
  {"MVG", mvgDepUrl, mvgDepParse, mvgFindUrl, mvgFindParse},
};

// ---------------------------------------------------------------- Filter der Haltestelle
static uint8_t lowerAt(const char* s, size_t i) {      // ASCII und ÄÖÜ
  const uint8_t c = uint8_t(s[i]);
  if (c >= 'A' && c <= 'Z') return c + 32;
  if (i && uint8_t(s[i - 1]) == 0xC3 && c >= 0x80 && c <= 0x9E) return c + 32;
  return c;
}

static bool contains(const char* text, const char* part, size_t n) {
  const size_t len = strlen(text);
  for (size_t i = 0; i + n <= len; i++) {
    size_t k = 0;
    while (k < n && lowerAt(text, i + k) == lowerAt(part, k)) k++;
    if (k == n) return true;
  }
  return false;
}

// Ruft f für jeden durch Kommas getrennten Eintrag auf, ohne Leerzeichen am Rand
template <class F> static void eachItem(const char* list, F f) {
  while (*list) {
    while (*list == ' ' || *list == ',' || *list == ';') list++;
    size_t n = 0;
    while (list[n] && list[n] != ',' && list[n] != ';') n++;
    size_t m = n;
    while (m && list[m - 1] == ' ') m--;
    if (m) f(list, m);
    list += n;
  }
}

bool matches(const Departure& d, const Stop& s) {
  if (!(s.modes >> d.mode & 1)) return false;
  bool only = false, hit = false, banned = false;
  eachItem(s.lines, [&](const char* p, size_t n) {
    const bool minus = *p == '-';
    if (minus) { p++; n--; }
    const bool same = n == strlen(d.line) && contains(d.line, p, n);
    if (minus) banned |= same;
    else { only = true; hit |= same; }
  });
  if (banned || (only && !hit)) return false;
  only = hit = false;
  eachItem(s.dirs, [&](const char* p, size_t n) { only = true; hit |= contains(d.dest, p, n); });
  return !only || hit;
}
