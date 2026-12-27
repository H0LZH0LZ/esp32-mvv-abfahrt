#include "live.h"
#include <stdio.h>
#include <string.h>
#include "parse.h"
#include "zeit.h"

// Reihenfolge: zuerst die Knoten, die am meisten bringen. Ausgesucht nach Fahrplan und gemessener Echtzeit am 27.12.2026:
// Bei rund 60 % der Fahrzeit liegt einer dieser Bahnhöfe noch vor dem Zug.
const LiveNode LIVE_NODES[LIVE_NODE_COUNT] = {
  {"de:09162:10", "Pasing"},
  {"de:09182:43227", "Holzkirchen"},
  {"de:09178:2680", "Freising"},
  {"de:09186:8181", "Rohrbach (Ilm)"},
  {"de:09162:5", "Ostbahnhof"},
  {"de:09761:400", "Augsburg-Oberhausen"},
  {"de:09663:294", "Würzburg-Heidingsfeld Ost"},
  {"de:09277:6325", "Bad Birnbach"},
  {"de:09162:8", "Donnersbergerbrücke"},
  {"de:09776:1546", "Lindau-Insel"},
  {"de:09275:4200", "Vilshofen (Niederbay)"},
  {"de:09172:42454", "Teisendorf"},
  {"de:09180:90198", "Farchant"},
  {"de:09577:16700", "Pappenheim"},
  {"de:09187:43675", "Kiefersfelden"},
  {"de:09183:80492", "Ampfing"},
  {"de:09187:41772", "Kolbermoor"},
  {"de:09173:4520", "Obergries"},
  {"de:09187:41915", "Rott (Inn) Bahnhof"},
  {"de:09181:503", "Kaufering"},
  {"de:09182:90188", "Osterhofen (Oberbay)"},
  {"de:09189:41119", "Tittmoning-Wiesmühl"},
  {"de:09274:10542", "Geisenhausen"},
};

void liveUrl(char* out, size_t size, int node, uint32_t now) {
  const uint32_t from = now - 30 * 60, local = from + localOffset(from);
  int y, m, d;
  civilFromUtc(local, y, m, d);
  snprintf(out, size, "https://efa.mvv-muenchen.de/ng/XML_DM_REQUEST?outputFormat=rapidJSON&version=10.4.18.18&type_dm=stop&name_dm=%s"
           "&mode=direct&useRealtime=1&limit=40&itdDate=%04d%02d%02d&itdTime=%02d%02d"
           "&includedMeans=checkbox&inclMOT_0=1&inclMOT_13=1&inclMOT_14=1&inclMOT_15=1&inclMOT_16=1",
           LIVE_NODES[node].id, y, m, d, int(local % 86400 / 3600), int(local % 3600 / 60));
}

void LiveTable::update(int node, const Departure* deps, int n, uint32_t now) {
  if (!t_ || node < 0 || node >= LIVE_NODE_COUNT) return;
  at_[node] = now;
  // Was vor über drei Stunden fuhr, braucht niemand mehr
  int k = 0;
  for (int i = 0; i < n_; i++) if (t_[i].planned + t_[i].delay * 60 + 3 * 3600 >= now) t_[k++] = t_[i];
  n_ = k;
  for (int i = 0; i < n; i++) {
    const Departure& d = deps[i];
    if (d.mode != M_TRAIN) continue;
    // Nach der planmäßigen Abfahrt meldet EFA pauschal „Plan minus 1 Sekunde“. Das ist keine Messung: den letzten echten Stand behalten
    if (d.planned <= now && d.expected <= d.planned && !d.cancelled) continue;
    LiveTrain x = {};
    copyText(x.line, sizeof(x.line), d.line);
    copyText(x.dest, sizeof(x.dest), d.dest);
    x.planned = d.planned;
    x.node = uint8_t(node);
    x.cancelled = d.cancelled;
    const int32_t s = int32_t(d.expected) - int32_t(d.planned);
    x.delay = int16_t((s >= 0 ? s + 30 : s - 30) / 60);
    int j = 0;                                   // dieselbe Linie kann zur selben Minute in beide Richtungen fahren, darum mit Ziel
    while (j < n_ && !(t_[j].node == x.node && t_[j].planned == x.planned && !strcmp(t_[j].line, x.line) && !strcmp(t_[j].dest, x.dest))) j++;
    if (!d.realtime && !d.cancelled) {           // keine Echtzeit mehr: auch den alten Wert vergessen
      if (j < n_) t_[j] = t_[--n_];
      continue;
    }
    if (j == n_) { if (n_ >= LIVE_MAX) continue; n_++; }
    t_[j] = x;
  }
}

static size_t quoted(char* out, size_t size, const char* s) {
  size_t n = 0;
  if (size < 3) return 0;
  out[n++] = '"';
  for (; *s && n + 3 < size; s++) {
    if (uint8_t(*s) < 0x20) continue;
    if (*s == '"' || *s == '\\') out[n++] = '\\';
    out[n++] = *s;
  }
  out[n++] = '"';
  return n;
}

size_t LiveTable::json(char* out, size_t size, uint32_t now) const {
  if (size < 2048) return 0;                      // allein der Kopf braucht rund 700 Zeichen
  size_t n = size_t(snprintf(out, size, "{\"t\":%lu,\"k\":[", (unsigned long)now));
  for (int i = 0; i < LIVE_NODE_COUNT; i++) { if (i) out[n++] = ','; n += quoted(out + n, size - n, LIVE_NODES[i].name); }
  n += size_t(snprintf(out + n, size - n, "],\"a\":["));
  for (int i = 0; i < LIVE_NODE_COUNT; i++) n += size_t(snprintf(out + n, size - n, "%s%ld", i ? "," : "", at_[i] ? long(now - at_[i]) : -1L));
  n += size_t(snprintf(out + n, size - n, "],\"d\":["));
  bool first = true;
  for (int i = 0; i < n_ && n + 160 < size; i++) {
    if (!first) out[n++] = ',';
    first = false;
    out[n++] = '[';
    n += quoted(out + n, size - n, t_[i].line);
    n += size_t(snprintf(out + n, size - n, ",%d,%lu,%d,%d,", t_[i].node, (unsigned long)t_[i].planned, t_[i].delay, t_[i].cancelled ? 1 : 0));
    n += quoted(out + n, size - n, t_[i].dest);
    out[n++] = ']';
  }
  n += size_t(snprintf(out + n, size - n, "]}"));
  return n;
}
