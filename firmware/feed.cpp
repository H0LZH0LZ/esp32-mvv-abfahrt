#include "feed.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "app.h"
#include "certs.h"
#include "config.h"
#include "core/live.h"
#include "core/parse.h"
#include "log.h"

namespace feed {
namespace {
constexpr size_t BUF_SIZE = 256 * 1024;       // größte erwartete Antwort: 30 Abfahrten mit vielen Hinweisen, rund 75 KB

struct PsramAlloc : ArduinoJson::Allocator {
  void* allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
  void  deallocate(void* p) override { heap_caps_free(p); }
  void* reallocate(void* p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
} psram;

char*      buf = nullptr;
Departure* deps = nullptr;
FoundStop  found[MAX_FOUND_STOPS], fresh[MAX_FOUND_STOPS];
int        foundN = 0;
bool       foundFailed = false;
volatile bool searchPending = false;
char       query[64];
State      st = {};
volatile uint32_t nextAt = 0;                 // millis der nächsten erlaubten Abfrage nach einem Fehler

// Live-Regiozüge: nur solange jemand die Regio-Karte offen hat, und immer hinter den Abfahrten der Tafel
LiveTable  live;
volatile uint32_t liveAsked = 0, livePause = 0;   // millis; 0 = nie
uint32_t   liveLast = 0;
int        liveNode = 0, liveFails = 0;

// Lädt url nach buf. Liefert die Länge oder -1; http enthält Statuscode oder Fehlernummer (< 0)
int download(const char* url, int& http) {
  WiFiClientSecure tls;
  tls.setCACert(ROOT_CERTS);                  // Zertifikat wird geprüft, siehe tools/make_certs.py
  tls.setHandshakeTimeout(15);
  HTTPClient h;
  h.useHTTP10(true);                          // keine zerstückelte Antwort
  h.setConnectTimeout(10000);
  h.setTimeout(20000);
  h.setUserAgent("ESP32-Abfahrtstafel/" FIRMWARE_VERSION);
  if (!h.begin(tls, url)) { http = -1; return -1; }
  http = h.GET();
  if (http != 200) {
    char e[80];
    if (http < 0 && tls.lastError(e, sizeof(e))) logf("TLS: %s", e);
    h.end();
    return -1;
  }
  const int size = h.getSize();               // -1 = unbekannt, dann bis zum Ende der Verbindung
  WiFiClient* s = h.getStreamPtr();
  int len = 0;
  uint32_t last = millis();
  while (len < int(BUF_SIZE) - 1 && (size < 0 || len < size)) {
    const int a = s->available();
    if (a > 0) {
      const int n = s->read(reinterpret_cast<uint8_t*>(buf) + len, min(a, int(BUF_SIZE) - 1 - len));
      if (n > 0) { len += n; last = millis(); continue; }
    }
    if (!s->connected() || millis() - last > 20000) break;
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  h.end();
  buf[len] = 0;
  if (size >= 0 && len < size) { http = -2; return -1; }     // abgeschnitten
  return len;
}

const Source& source() { Lock l; return SOURCES[tafel->cfg[P_SOURCE]]; }

void search() {
  char q[64];
  { Lock l; memcpy(q, query, sizeof(q)); }
  const Source& src = source();
  char url[512];
  src.findUrl(url, sizeof(url), q);
  int http, n = -1;
  const int len = download(url, http);
  if (len >= 0) n = src.findParse(buf, size_t(len), fresh, MAX_FOUND_STOPS, &psram);
  logf("Suche: %s", n < 0 ? "fehlgeschlagen" : (String(n) + " Treffer").c_str());
  Lock l;
  foundFailed = n < 0;
  foundN = max(n, 0);
  memcpy(found, fresh, sizeof(found));
  searchPending = false;
}

// Welche Haltestelle ist dran? Je Haltestelle höchstens alle FETCH_S Sekunden. Beim automatischen
// Wechsel gilt der Abstand insgesamt, außer eine Haltestelle hat noch keine oder sehr alte Daten.
bool due(char* id, uint32_t now, uint32_t lastAny) {
  Lock l;
  if (!tafel->stopCount() || tafel->brightness(now, millis()) == 0) return false;   // dunkel: Server schonen
  const int i = tafel->current();
  const uint32_t at = tafel->fetchedAt(i);
  strlcpy(id, tafel->stop(i).id, sizeof(Stop::id));
  if (!at || now < at) return true;
  if (now - at < FETCH_S) return false;
  return millis() - lastAny >= FETCH_S * 1000 || now - at > 120;
}

void departures(const char* id) {
  const Source& src = source();
  char url[512];
  src.depUrl(url, sizeof(url), id, FETCH_LIMIT);
  int http, n = -1;
  const uint32_t t0 = millis();
  const int len = download(url, http);
  if (len >= 0) n = src.depParse(buf, size_t(len), deps, MAX_DEPS, &psram);
  const uint32_t took = millis() - t0, now = utcNow();
  Lock l;
  st.httpCode = http;
  st.bytes    = max(len, 0);
  st.tookMs   = took;
  if (&src != &SOURCES[tafel->cfg[P_SOURCE]]) return;        // Quelle inzwischen gewechselt
  if (n >= 0) {
    if (st.failures) logf("Abfahrten wieder da");
    st.failures = 0;
    nextAt = 0;
    tafel->setDepartures(id, deps, n, now);
    return;
  }
  // Abstand nach jedem Fehler verdoppeln; lehnt der Server ab, gleich lange warten
  const uint32_t wait = http == 403 || http == 429 ? FETCH_MAX_S : min<uint32_t>(FETCH_MAX_S, FETCH_S << min<uint32_t>(st.failures, 5));
  st.failures++;
  nextAt = (millis() + wait * 1000) | 1;
  tafel->setFault(id, len >= 0 ? Fault::Data : http > 0 ? Fault::Server : Fault::Network);
  logf("%s: Abfrage fehlgeschlagen (%s %d), neuer Versuch in %lu s", src.name,
       len >= 0 ? "Antwort unlesbar," : http > 0 ? "HTTP" : "Verbindung", http, (unsigned long)wait);
}

bool liveDue(uint32_t now) {
  if (!liveAsked || millis() - liveAsked > LIVE_WANT_S * 1000) return false;
  if (livePause && int32_t(livePause - millis()) > 0) return false;
  bool first;                                 // die erste Runde schneller, damit die Karte bald Echtzeit zeigt
  { Lock l; first = !live.fetchedAt(liveNode) || now - live.fetchedAt(liveNode) > 600; }
  return millis() - liveLast >= (first ? 2 : LIVE_GAP_S) * 1000;
}

void liveFetch(uint32_t now) {
  char url[512];
  liveUrl(url, sizeof(url), liveNode, now);
  int http, n = -1;
  const int len = download(url, http);
  if (len >= 0) n = SOURCES[0].depParse(buf, size_t(len), deps, LIVE_DEPS, &psram);
  liveLast = millis();
  if (n < 0) {
    const uint32_t wait = http == 403 || http == 429 ? FETCH_MAX_S : min<uint32_t>(FETCH_MAX_S, FETCH_S << min(liveFails, 5));
    liveFails++;
    livePause = (millis() + wait * 1000) | 1;
    logf("Live-Karte: %s nicht lesbar (%d), Pause %lu s", LIVE_NODES[liveNode].name, http, (unsigned long)wait);
  } else {
    liveFails = 0;
    livePause = 0;
    Lock l;
    live.update(liveNode, deps, n, utcNow());
  }
  liveNode = (liveNode + 1) % LIVE_NODE_COUNT;
}

void task(void*) {
  uint32_t lastAny = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(200));
    if (WiFi.status() != WL_CONNECTED) {
      if (searchPending) { Lock l; foundFailed = true; foundN = 0; searchPending = false; }
      continue;
    }
    if (searchPending) search();
    const uint32_t now = utcNow();
    if (!now || (nextAt && int32_t(nextAt - millis()) > 0)) continue;
    char id[sizeof(Stop::id)];
    if (!due(id, now, lastAny)) {
      if (liveDue(now)) liveFetch(now);
      continue;
    }
    lastAny = millis();
    departures(id);
  }
}
}  // namespace

void begin() {
  buf  = static_cast<char*>(bigAlloc(BUF_SIZE));
  static_assert(LIVE_DEPS >= MAX_DEPS, "deps dient beiden Abfragen");
  deps = static_cast<Departure*>(bigAlloc(sizeof(Departure) * LIVE_DEPS));
  live.attach(static_cast<LiveTrain*>(bigAlloc(sizeof(LiveTrain) * LIVE_MAX)));
  if (!buf || !deps) { logf("FEHLER: kein PSRAM fuer Abfragen"); return; }
  xTaskCreatePinnedToCore(task, "feed", 14 * 1024, nullptr, 1, nullptr, 0);
}

bool startSearch(const String& q) {
  Lock l;
  if (searchPending) return false;
  strlcpy(query, q.c_str(), sizeof(query));
  searchPending = true;
  return true;
}
bool searching() { return searchPending; }
int results(FoundStop* out, bool& failed) {
  Lock l;
  memcpy(out, found, sizeof(found));
  failed = foundFailed;
  return foundN;
}
size_t liveJson(char* out, size_t size) {
  liveAsked = millis() | 1;
  Lock l;
  return live.json(out, size, utcNow());
}
State state() {
  Lock l;
  State s = st;
  s.nextIn = nextAt && int32_t(nextAt - millis()) > 0 ? (nextAt - millis()) / 1000 : 0;
  return s;
}
}  // namespace feed
