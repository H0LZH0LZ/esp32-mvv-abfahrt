#include "feed.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <new>
#include <utility>
#include "app.h"
#include "certs.h"
#include "config.h"
#include "core/gunzip.h"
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
char*      packed = nullptr;                    // zweiter Puffer: Antworten kommen gepackt an
Departure* deps = nullptr;
FoundStop  found[MAX_FOUND_STOPS], fresh[MAX_FOUND_STOPS];
int        foundN = 0;
bool       foundFailed = false;
volatile bool searchPending = false;
char       query[64];
State      st = {};
volatile uint32_t nextAt = 0;                 // millis der nächsten erlaubten Abfrage nach einem Fehler

// Live-Fahrzeuge der Karte: nur solange jemand sie offen hat, und immer hinter den Abfahrten der Tafel.
// Eigene Sperre, damit das Zeichnen nie auf die Tabelle wartet
LiveTable* live = nullptr;                    // im PSRAM, interner Speicher ist knapp
SemaphoreHandle_t liveMutex = nullptr;
struct LiveLock { LiveLock() { xSemaphoreTake(liveMutex, portMAX_DELAY); } ~LiveLock() { xSemaphoreGive(liveMutex); } };
volatile uint32_t liveAsked = 0;              // millis; 0 = nie
uint32_t   liveLast = 0, livePause = 0, liveGap = 0;
int        liveFails = 0;
bool       liveOpen() { return liveAsked && millis() - liveAsked < LIVE_BACK_S * 1000; }

// Nimmt die Antwort in buf auf
struct Sink : Stream {
  int len = 0;
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* p, size_t n) override {
    const size_t k = min(n, size_t(int(BUF_SIZE) - 1 - len));
    memcpy(buf + len, p, k);
    len += int(k);
    return k;                                 // weniger als n: zu lang, die Bibliothek bricht ab
  }
  int  available() override { return 0; }
  int  read() override { return -1; }
  int  peek() override { return -1; }
  void flush() override {}
};
WiFiClientSecure tls;                         // eine einzige Verbindung; für die Karte bleibt sie zwischen den Abfragen offen
HTTPClient http_;

void hangUp() { http_.setReuse(false); http_.end(); tls.stop(); }

// Lädt url nach buf. Liefert die Länge oder -1; http enthält Statuscode oder Fehlernummer (< 0)
int download(const char* url, int& http) {
  const bool keep = liveOpen();
  for (int attempt = 0;; attempt++) {
    const bool reused = tls.connected();
    if (!reused) {
      tls.stop();
      tls.setCACert(ROOT_CERTS);              // Zertifikat wird geprüft, siehe tools/make_certs.py
      tls.setHandshakeTimeout(15);
    }
    http_.setReuse(keep);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    http_.setAcceptEncoding("gzip");          // rund ein Fünfzehntel der Bytes
#endif
    http_.setConnectTimeout(10000);
    http_.setTimeout(20000);
    http_.setUserAgent("ESP32-Abfahrtstafel/" FIRMWARE_VERSION);
    if (!http_.begin(tls, url)) { http = -1; hangUp(); return -1; }
#if ESP_ARDUINO_VERSION_MAJOR < 3
    http_.addHeader("Accept-Encoding", "gzip");
#endif
    http = http_.GET();
    if (http < 0 && reused && !attempt) { hangUp(); continue; }    // Server hat die offene Verbindung inzwischen beendet
    if (http != 200) {
      char e[80];
      if (http < 0 && tls.lastError(e, sizeof(e))) logf("TLS: %s", e);
      hangUp();
      return -1;
    }
    Sink sink;
    const int size = http_.getSize(), r = http_.writeToStream(&sink);
    buf[sink.len] = 0;
    if (r < 0 || (size >= 0 && sink.len < size)) { http = -2; hangUp(); return -1; }     // abgeschnitten
    if (keep) http_.end(); else hangUp();
    if (!isGzip(reinterpret_cast<uint8_t*>(buf), size_t(sink.len))) return sink.len;
    const int len = gunzip(reinterpret_cast<uint8_t*>(buf), size_t(sink.len), reinterpret_cast<uint8_t*>(packed), BUF_SIZE - 1);
    if (len < 0) { http = -3; return -1; }    // beschädigt
    std::swap(buf, packed);
    buf[len] = 0;
    return len;
  }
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

void liveStep(uint32_t now) {
  if (!liveOpen()) { if (tls.connected()) hangUp(); return; }
  if ((livePause && int32_t(livePause - millis()) > 0) || millis() - liveLast < liveGap) return;
  livePause = 0;
  LiveTable::Job job;
  char url[512];
  { LiveLock l; if (!live->next(job, now)) return; live->url(url, sizeof(url), job); }
  int http;
  const int len = download(url, http);
  bool ok = len >= 0;
  // Nur dieser Task ändert die Reihenfolge der Tabelle, job gilt darum noch
  if (ok) { LiveLock l; ok = job.node >= 0 ? live->board(job, buf, size_t(len), utcNow(), &psram) : live->trip(job, buf, size_t(len), utcNow(), &psram); }
  liveLast = millis();
  liveGap = job.back ? LIVE_BACK_GAP_MS : LIVE_GAP_MS;
  if (ok) { liveFails = 0; return; }
  const uint32_t wait = http == 403 || http == 429 ? FETCH_MAX_S : min<uint32_t>(FETCH_MAX_S, 10u << min(liveFails, 6));
  liveFails++;
  livePause = (millis() + wait * 1000) | 1;
  logf("Live-Karte: Abfrage fehlgeschlagen (%d), Pause %lu s", http, (unsigned long)wait);
}

void task(void*) {
  uint32_t lastAny = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(liveOpen() ? 50 : 200));
    if (WiFi.status() != WL_CONNECTED) {
      if (searchPending) { Lock l; foundFailed = true; foundN = 0; searchPending = false; }
      continue;
    }
    if (searchPending) search();
    const uint32_t now = utcNow();
    if (!now || (nextAt && int32_t(nextAt - millis()) > 0)) continue;
    char id[sizeof(Stop::id)];
    if (!due(id, now, lastAny)) {
      liveStep(now);
      continue;
    }
    lastAny = millis();
    departures(id);
  }
}
}  // namespace

void begin() {
  buf  = static_cast<char*>(bigAlloc(BUF_SIZE));
  deps = static_cast<Departure*>(bigAlloc(sizeof(Departure) * MAX_DEPS));
  live = new (bigAlloc(sizeof(LiveTable))) LiveTable;
  live->attach(static_cast<LiveTrip*>(bigAlloc(sizeof(LiveTrip) * LIVE_MAX)));
  liveMutex = xSemaphoreCreateMutex();
  packed = static_cast<char*>(bigAlloc(BUF_SIZE));
  if (!buf || !packed || !deps) { logf("FEHLER: kein PSRAM fuer Abfragen"); return; }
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
size_t liveJson(char* out, size_t size, uint8_t groups, const char* uids, const char* buses, uint32_t since) {
  if (!liveMutex) return 0;
  liveAsked = millis() | 1;
  LiveLock l;
  live->want(groups, uids, buses, utcNow());
  return live->json(out, size, since, utcNow());
}
State state() {
  Lock l;
  State s = st;
  s.nextIn = nextAt && int32_t(nextAt - millis()) > 0 ? (nextAt - millis()) / 1000 : 0;
  return s;
}
}  // namespace feed
