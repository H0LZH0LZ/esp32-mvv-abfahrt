#include "web.h"
#include <WebServer.h>
#include <WiFi.h>
#include <sys/time.h>
#include "app.h"
#include "config.h"
#include "core/live.h"
#include "core/parse.h"
#include "core/rle.h"
#include "core/zeit.h"
#include "feed.h"
#include "log.h"
#include "names.h"
#include "net.h"
#include "store.h"
#include "webpage.h"
#include "mappage.h"
#include "mapdata.h"

namespace web {
namespace {
WebServer server(80);
uint8_t*  rle = nullptr;
uint32_t  reconnectAt = 0, restartAt = 0;      // 0 = nichts geplant

String quote(const char* s) {
  String o = "\"";
  for (; *s; s++) {
    const char c = *s;
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (uint8_t(c) < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
    else o += c;
  }
  return o + '"';
}
String quote(const String& s) { return quote(s.c_str()); }

void json(const String& s) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", s);
}
void result(const char* code) { json(String("{\"r\":\"") + code + "\"}"); }   // Text dazu hat die Seite

// Fahrplankarte: gepackt aus dem Flash. Kennt der Browser den Stand schon, genügt ein „unverändert“
void sendMap(const char* type, const uint8_t* data, size_t len, const char* tag) {
  server.sendHeader("Cache-Control", "no-cache");
  server.sendHeader("ETag", tag);
  if (server.header("If-None-Match") == tag) { server.send(304); return; }
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, type, reinterpret_cast<const char*>(data), len);
}

void sendLive() {
  static char* out = static_cast<char*>(bigAlloc(LIVE_JSON));
  if (!out || !net::online() || !utcNow()) { json("{\"off\":1}"); return; }
  const String uids = server.arg("v"), buses = server.arg("n");
  const size_t n = feed::liveJson(out, LIVE_JSON, uint8_t(server.arg("g").toInt()), uids.c_str(), buses.c_str(),
                                  uint32_t(strtoul(server.arg("s").c_str(), nullptr, 10)));
  if (!n) { json("{\"off\":1}"); return; }
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "application/json", out, n);
}

void sendConfig() {
  String j = "{\"p\":{";
  Lock l;
  for (int i = 0; i < PARAM_COUNT; i++) {
    const ParamInfo& p = PARAMS[i];
    if (i) j += ',';
    j += String('"') + p.key + "\":[" + tafel->cfg[i] + ',' + p.min + ',' + p.max + ',' + p.def + ']';
  }
  json(j + "}}");
}

void apply(int i, long v) {
  Lock l;
  const int before = tafel->cfg[i];
  tafel->cfg.set(i, v);
  if (tafel->cfg[i] != before) settingChanged(i);
}

void postConfig() {
  for (int i = 0; i < PARAM_COUNT; i++) if (server.hasArg(PARAMS[i].key)) apply(i, server.arg(PARAMS[i].key).toInt());
  sendConfig();
}

void postDefaults() {
  for (int i = 0; i < PARAM_COUNT; i++) if (i != P_LANG) apply(i, PARAMS[i].def);
  sendConfig();
}

void sendStops() { Lock l; json(store::stopsJson(*tafel)); }

void postStops() {
  static Stop s[MAX_STOPS];
  int n;
  if (!store::parseStops(server.arg("list"), s, n)) { result("invalid"); return; }
  { Lock l; tafel->setStops(s, n); stopsChanged(); }
  sendStops();
}

void sendFind() {
  if (server.hasArg("q")) {
    String q = server.arg("q");
    q.trim();
    if (q.length() < 2 || !net::online()) { json("{\"running\":0,\"failed\":1,\"stops\":[]}"); return; }
    feed::startSearch(q);
  }
  if (feed::searching()) { json("{\"running\":1}"); return; }
  static FoundStop f[MAX_FOUND_STOPS];
  bool failed;
  const int n = feed::results(f, failed);
  String j = String("{\"running\":0,\"failed\":") + (failed ? 1 : 0) + ",\"stops\":[";
  for (int i = 0; i < n; i++)
    j += String(i ? "," : "") + "{\"id\":" + quote(f[i].id) + ",\"name\":" + quote(f[i].name) + ",\"place\":" + quote(f[i].place) + "}";
  json(j + "]}");
}

void postKey() {
  const bool lng = server.arg("long") == "1", boot = server.arg("k") == "boot";
  Lock l;
  const uint32_t now = utcNow(), ms = millis();
  if (boot) { if (lng) { requestAp(); tafel->bootLong(ms); } else tafel->bootShort(now, ms); }
  else if (lng) tafel->keyLong(now, ms);
  else tafel->keyShort(now, ms);
  result("ok");
}

void sendFrame() {
  size_t n;
  { Lock l; n = rleEncode(frame, tafel->brightness(utcNow(), millis()) == 0, rle); }
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(n);
  server.send(200, "application/octet-stream", "");
  server.sendContent(reinterpret_cast<const char*>(rle), n);
}

void sendStatus() {
  const bool on = net::online();
  const feed::State f = feed::state();
  const uint32_t now = utcNow();
  char clock[6] = "";
  if (now) formatClock(now, clock);
  String j = "{" + names::json() + ",\"online\":" + (on ? 1 : 0) + ",\"ssid\":" + quote(on ? WiFi.SSID() : String()) +
             ",\"ip\":\"" + (on ? WiFi.localIP().toString() : String()) + "\",\"rssi\":" + (on ? WiFi.RSSI() : 0) +
             ",\"ap\":" + (net::apOn() ? 1 : 0) + ",\"appass\":" + (net::apPass().length() ? 1 : 0);
  {
    Lock l;
    const int i = tafel->current();
    const bool any = tafel->stopCount() > 0;
    j += String(",\"source\":\"") + SOURCES[tafel->cfg[P_SOURCE]].name + "\",\"stop\":" + quote(any ? tafel->stop(i).name : "") +
         ",\"age\":" + (any && tafel->fetchedAt(i) && now ? int(now - tafel->fetchedAt(i)) : -1) +
         ",\"deps\":" + (any ? tafel->count(i) : 0) + ",\"live\":" + (any ? tafel->realtimeCount(i) : 0) +
         ",\"dark\":" + (tafel->brightness(now, millis()) == 0 ? 1 : 0);
  }
  j += String(",\"http\":") + f.httpCode + ",\"bytes\":" + f.bytes + ",\"took\":" + f.tookMs + ",\"fails\":" + f.failures + ",\"retry\":" + f.nextIn +
       ",\"fps\":" + String(framesPerSecond(), 1) + ",\"heap\":" + ESP.getFreeHeap() / 1024 + ",\"psram\":" + ESP.getFreePsram() / 1024 +
       ",\"up\":" + millis() / 1000 + ",\"v\":\"" FIRMWARE_VERSION "\",\"time\":\"" + clock + "\",\"nets\":[";
  for (int i = 0; i < net::count(); i++) j += (i ? "," : "") + quote(net::ssid(i));
  json(j + "]}");
}

void postTime() {
  const double ms = server.arg("t").toDouble();
  if (ms > 1.7e12 && ms < 4.1e12 && !utcNow()) {   // Zeit aus dem Internet hat Vorrang
    timeval tv = {time_t(ms / 1000), 0};
    settimeofday(&tv, nullptr);
  }
  result("ok");
}

// Erster Aufruf startet die Suche, weitere (mit ?poll) holen das Ergebnis ab
void sendScan() {
  if (!server.hasArg("poll")) net::startScan();
  if (net::scanning()) { json("{\"running\":1}"); return; }
  String j = "{\"running\":0,\"networks\":[";
  for (int i = 0; i < net::foundCount(); i++) {
    const net::Found& f = net::found(i);
    j += String(i ? "," : "") + "{\"ssid\":" + quote(f.ssid) + ",\"rssi\":" + f.rssi + ",\"open\":" + (f.open ? 1 : 0) + "}";
  }
  json(j + "]}");
}

void reconnectSoon() { reconnectAt = (millis() + 500) | 1; }   // erst antworten

void postWifi() {
  String ssid = server.arg("ssid");
  ssid.trim();
  if (!net::validNet(ssid, server.arg("pw"))) { result("invalid"); return; }
  if (!net::add(ssid, server.arg("pw"))) { result("full"); return; }
  result("ok");
  reconnectSoon();
}

void postWifiDelete() {
  const String ssid = server.arg("ssid");
  const bool current = net::online() && WiFi.SSID() == ssid;
  if (!net::remove(ssid)) { result("notfound"); return; }
  result("ok");
  if (current) reconnectSoon();
}

// Was das Display über das WLAN wissen muss, als Kopie für den Zeichen-Task
void shareNet() {
  NetInfo n = {};
  n.online = net::online();
  n.ap     = net::apOn();
  if (n.online) { strlcpy(n.ssid, WiFi.SSID().c_str(), sizeof(n.ssid)); strlcpy(n.ip, WiFi.localIP().toString().c_str(), sizeof(n.ip)); }
  strlcpy(n.host, names::host().c_str(), sizeof(n.host));
  strlcpy(n.apPass, net::apPass().c_str(), sizeof(n.apPass));
  Lock l;
  tafel->net = n;
}

void task(void*) {
  net::begin();
  server.begin();
  uint32_t shared = 0;
  for (;;) {
    const uint32_t ms = millis();
    server.handleClient();
    if (takeApRequest()) net::openAp(ms);
    net::loop(ms);
    if (ms - shared > 300) { shared = ms; shareNet(); }
    if (reconnectAt && int32_t(ms - reconnectAt) >= 0) { reconnectAt = 0; net::reconnect(); }
    if (restartAt && int32_t(ms - restartAt) >= 0) { Lock l; store::wipe(); ESP.restart(); }
    vTaskDelay(pdMS_TO_TICKS(4));
  }
}
}  // namespace

void begin() {
  rle = static_cast<uint8_t*>(bigAlloc(RLE_MAX));
  server.on("/", HTTP_GET, [] {
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html; charset=utf-8", reinterpret_cast<const char*>(PAGE_GZ), PAGE_GZ_LEN);
  });
  server.on("/font.woff2", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "max-age=31536000");
    server.send_P(200, "font/woff2", reinterpret_cast<const char*>(FONT_WOFF2), FONT_WOFF2_LEN);
  });
  static const char* wanted[] = {"If-None-Match"};
  server.collectHeaders(wanted, 1);
  server.on("/karte", HTTP_GET, [] { server.sendHeader("Location", "/karte/"); server.send(302, "text/plain", ""); });
  server.on("/karte/", HTTP_GET, [] { sendMap("text/html; charset=utf-8", MAP_PAGE_GZ, MAP_PAGE_GZ_LEN, MAP_PAGE_TAG); });
  server.on("/karte/karte-daten.json", HTTP_GET, [] { sendMap("application/json", MAP_DATA_GZ, MAP_DATA_GZ_LEN, MAP_DATA_TAG); });
  server.on("/karte/karte-busse.json", HTTP_GET, [] { sendMap("application/json", MAP_BUS_GZ, MAP_BUS_GZ_LEN, MAP_DATA_TAG); });
  server.on("/api/live", HTTP_POST, sendLive);
  server.on("/api/config", HTTP_GET, sendConfig);
  server.on("/api/config", HTTP_POST, postConfig);
  server.on("/api/defaults", HTTP_POST, postDefaults);
  server.on("/api/stops", HTTP_GET, sendStops);
  server.on("/api/stops", HTTP_POST, postStops);
  server.on("/api/find", HTTP_GET, sendFind);
  server.on("/api/key", HTTP_POST, postKey);
  server.on("/api/frame", HTTP_GET, sendFrame);
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/api/log", HTTP_GET, [] { server.sendHeader("Cache-Control", "no-store"); server.send(200, "text/plain; charset=utf-8", logText()); });
  server.on("/api/time", HTTP_POST, postTime);
  server.on("/api/scan", HTTP_GET, sendScan);
  server.on("/api/wifi", HTTP_POST, postWifi);
  server.on("/api/wifi/delete", HTTP_POST, postWifiDelete);
  server.on("/api/appass", HTTP_POST, [] { result(net::setApPass(server.arg("pw")) ? "ok" : "invalid"); });
  server.on("/api/host", HTTP_POST, [] { result(names::set(server.arg("name")) ? "ok" : "badname"); });
  server.on("/api/factory", HTTP_POST, [] { result("ok"); restartAt = (millis() + 800) | 1; });
  server.onNotFound([] {
    if (!net::apOn()) { server.send(404, "text/plain", "404"); return; }
    // Setup-WLAN: das Handy fragt fremde Adressen ab und öffnet dann von selbst diese Seite
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
    server.send(302, "text/plain", "");
  });
  xTaskCreatePinnedToCore(task, "web", 10 * 1024, nullptr, 2, nullptr, 0);
}
}  // namespace web
