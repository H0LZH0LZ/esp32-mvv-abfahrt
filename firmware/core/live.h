// Live-Fahrzeuge für die Fahrplankarte im Gerät. Zwei Stufen:
// 1. Wenige Knoten (Abfahrtslisten) verraten, welche Fahrten unterwegs sind, samt ihrer Fahrtnummer.
// 2. Der Fahrtverlauf jeder Fahrt nennt die Verspätung an allen Halten. Gefragt wird nur nach Fahrzeugen, die auf der Karte zu sehen sind.
// Die Karte rechnet die Lage weiter aus dem Fahrplan aus und verschiebt sie um diese Verspätung.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "parse.h"

enum LiveGroup : uint8_t { LIVE_S, LIVE_U, LIVE_TRAM, LIVE_REGIO, LIVE_GROUPS };
struct LiveNode { const char* id; const char* name; uint8_t group; };   // name wie in web/karte-daten.json (prüft tools/gen_pages.py)
extern const LiveNode LIVE_NODES[];
constexpr int LIVE_NODE_COUNT = 31;
constexpr int LIVE_MAX    = 1600;                            // gemerkte Fahrten
constexpr int LIVE_POINTS = 48;                              // Stellen einer Fahrt, an denen sich die Verspätung ändert
constexpr size_t LIVE_JSON = 160 * 1024;

struct LivePoint { int16_t at, delay; };                     // Minuten seit base, Verspätung in Minuten
struct LiveTrip {
  char     line[12], dest[28];
  char     ref[36];                                          // Linie und Fahrtnummer in der Zählung des Servers
  int32_t  code;
  uint32_t planned, base, end;                               // UTC: Abfahrt am Knoten, erster Halt, letzter Halt (0 = noch unbekannt)
  uint32_t askedAt, wantedAt;                                // letzter Fahrtverlauf, zuletzt auf einer Karte zu sehen
  uint16_t uid, rank;
  uint8_t  node, count, fails;
  bool     cancelled;
  LivePoint p[LIVE_POINTS];
};

class LiveTable {
 public:
  void attach(LiveTrip* memory) { t_ = memory; n_ = 0; }
  // groups: Bitmaske der gezeigten Verkehrsmittel; uids: Fahrten im Bild, die wichtigste zuerst, „12,7,30“
  void want(uint8_t groups, const char* uids, uint32_t now);
  // Nächste Abfrage: Knoten vor Fahrten. Liefert false, wenn gerade alles frisch ist
  struct Job { int node, trip; uint32_t from; };
  bool next(Job& job, uint32_t now) const;
  void url(char* out, size_t size, const Job& job) const;
  bool board(const Job& job, const char* json, size_t len, uint32_t now, JsonAlloc* mem);   // false = Antwort unlesbar
  bool trip(const Job& job, const char* json, size_t len, uint32_t now, JsonAlloc* mem);
  // {"t":Zeit,"k":[Knoten],"d":[[uid,Linie,Knoten,Abfahrt,"Ziel",Ausfall,erster Halt,[Minute,Verspätung,…]],…]}, Zeiten in Minuten seit 1970
  size_t json(char* out, size_t size, uint32_t now) const;
  int  count() const { return n_; }
  const LiveTrip& operator[](int i) const { return t_[i]; }

 private:
  void prune(uint32_t now);
  void drop(uint32_t now);
  LiveTrip* t_ = nullptr;
  int       n_ = 0;
  uint16_t  uid_ = 0;
  uint32_t  until_[LIVE_NODE_COUNT] = {};                    // bis hierhin sind die Abfahrten des Knotens bekannt
  uint32_t  groupAt_[LIVE_GROUPS] = {};
};
constexpr uint32_t LIVE_WANT_S = 45;                         // so lange nach dem letzten Abruf der Karte wird noch gefragt
constexpr uint32_t LIVE_FRESH_S = 75;                        // so lange gilt ein Fahrtverlauf als frisch
