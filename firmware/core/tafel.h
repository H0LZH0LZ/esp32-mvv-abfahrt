// Die Abfahrtstafel: hält Haltestellen, Abfahrten und Einstellungen und zeichnet daraus das Bild.
// Derselbe Code läuft auf dem Board, in den Tests am PC und als WebAssembly in der Demo.
#pragma once
#include "draw.h"
#include "model.h"
#include "settings.h"

struct NetInfo {
  bool online, ap;            // im Heimnetz / Setup-WLAN offen
  char ssid[33], ip[16], apPass[64];
  char host[40];              // Name im Heimnetz, ohne .local
};

enum class Fault : uint8_t { None, Network, Server, Data };   // letzte Abfrage

class Tafel {
public:
  Settings cfg;
  NetInfo  net = {};

  // Haltestellen
  void        setStops(const Stop* s, int n);        // behält Abfahrten bekannter Haltestellen
  int         stopCount() const { return stopN; }
  const Stop& stop(int i) const { return stops[i]; }
  int         current() const { return cur; }
  void        select(int i, uint32_t ms);

  // Daten: now in UTC-Sekunden, 0 = Uhrzeit noch unbekannt
  void     setDepartures(const char* stopId, const Departure* d, int n, uint32_t now);
  void     setFault(const char* stopId, Fault f);
  uint32_t fetchedAt(int i) const { return boards[i].at; }   // 0 = noch nie
  Fault    fault(int i) const { return boards[i].fault; }
  int      count(int i) const { return boards[i].n; }
  int      realtimeCount(int i) const;
  void     dropData();                               // z. B. nach Wechsel der Datenquelle

  // Tasten
  void bootShort(uint32_t now, uint32_t ms);         // nächste Haltestelle
  void bootLong(uint32_t ms);                        // WLAN-Info (das Setup-WLAN öffnet die Firmware)
  void keyShort(uint32_t now, uint32_t ms);          // Filter
  void keyLong(uint32_t now, uint32_t ms);           // dunkel schalten
  int  filter() const { return mode; }               // -1 = alle, sonst Mode

  int  brightness(uint32_t now, uint32_t ms) const;  // 0..100, 0 = Display aus
  void render(uint16_t* px, uint32_t now, uint32_t ms);

private:
  struct Board { Departure d[MAX_DEPS]; int n; uint32_t at; Fault fault; };
  struct Slide { uint32_t key; float y; };

  Stop     stops[MAX_STOPS] = {};
  Board    boards[MAX_STOPS] = {};
  int      stopN = 0, cur = 0, mode = -1;
  bool     dark = false, infoOn = false;
  uint32_t infoAt = 0, wakeUntil = 0, cycleAt = 0, scrollAt = 0, lastMs = 0;
  Slide    slides[8] = {};
  int      slideN = 0;

  const char* T(const char* de, const char* en) const { return cfg[P_LANG] ? en : de; }
  bool nightNow(uint32_t now) const;
  bool wake(uint32_t now, uint32_t ms);              // true = Taste hat nur geweckt
  int  visible(uint32_t now, const Departure** out, int max) const;
  void header(Canvas& c, uint32_t now, const char* title, bool chip);
  void rowStation(Canvas& c, int y, int h, const Departure& d, uint32_t now, uint32_t ms, bool dim);
  void rowBand(Canvas& c, int y, int h, const Departure& d, uint32_t now, uint32_t ms, bool dim);
  void message(Canvas& c, const char* title, const char* const* lines, int n, bool warn);
  void info(Canvas& c);
  void dest(Canvas& c, int x, int y, int w, const char* s, const Font& f, uint16_t col, uint32_t ms, bool strike);
};

// Kürzt einen Zielnamen in sinnvollen Schritten ("Hauptbahnhof" -> "Hbf"), bis er in w Pixel passt
void shorten(char* out, size_t size, const char* in, const Font& f, int w);
const char* modeName(int mode, bool en);
