// Live-Fahrzeuge für die Fahrplankarte im Gerät. Zwei Stufen:
// 1. Wenige Knoten (Abfahrtslisten) verraten, welche Fahrten unterwegs sind, samt ihrer Fahrtnummer.
// 2. Der Fahrtverlauf jeder Fahrt nennt die Verspätung an allen Halten. Gefragt wird nur nach Fahrzeugen, die auf der Karte zu sehen sind.
// Die Karte rechnet die Lage weiter aus dem Fahrplan aus und verschiebt sie um diese Verspätung.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "parse.h"

enum LiveGroup : uint8_t { LIVE_S, LIVE_U, LIVE_TRAM, LIVE_REGIO, LIVE_BUS, LIVE_GROUPS };
struct LiveNode { const char* id; const char* name; uint8_t group; };   // name wie in web/karte-daten.json (prüft tools/gen_pages.py)
extern const LiveNode LIVE_NODES[];
constexpr int LIVE_NODE_COUNT = 31;
constexpr int LIVE_BUS_NODES  = 400;                         // höchstens; die Kennungen stehen in live_bus.h, erzeugt aus web/karte-busse.json
constexpr int LIVE_MAX    = 4000;                            // gemerkte Fahrten
constexpr int LIVE_POINTS = 48;                              // Stellen einer Fahrt, an denen sich die Verspätung ändert
constexpr size_t LIVE_JSON = 80 * 1024;

struct LivePoint { int16_t at, delay; };                     // Minuten seit base, Verspätung in Minuten
struct LiveTrack { int16_t at; char name[5]; bool changed; };                // Minuten seit base, Gleis, anders als geplant
constexpr int LIVE_TRACKS = 32;
struct LiveTrip {
  char     line[12], dest[28];
  char     ref[36];                                          // Linie und Fahrtnummer in der Zählung des Servers
  int32_t  code;
  uint32_t planned, base, end;                               // UTC: Abfahrt am Knoten, erster Halt, letzter Halt (0 = noch unbekannt)
  uint32_t askedAt, wantedAt;                                // letzter Fahrtverlauf, zuletzt auf einer Karte zu sehen
  uint32_t uid;
  uint16_t rank, node;                                       // node: LIVE_NODES, dahinter die Knoten der Busse
  uint8_t  count, fails, tracks;
  bool     cancelled;
  LivePoint p[LIVE_POINTS];
  LiveTrack track[LIVE_TRACKS];                              // Regio alle Halte, S-Bahn nur geänderte Gleise
};

class LiveTable {
 public:
  void attach(LiveTrip* memory) { t_ = memory; n_ = 0; }
  // groups: Bitmaske der gezeigten Verkehrsmittel; uids: Fahrten im Bild, die wichtigste zuerst, „12,7,30“
  // buses: Für Busse gibt es zu viele Knoten. Die Karte nennt die nötigen und die Zeitspanne (Minuten seit 1970): „3:29972900:29972930,…“
  void want(uint8_t groups, const char* uids, const char* buses, uint32_t now);
  // Nächste Abfrage, in dieser Reihenfolge (Wunsch des Nutzers): U-Bahn, S-Bahn, Regio, Tram, Bus, je Art zuerst die Knoten, dann die Fahrten im Bild.
  // Ist die offene Karte fertig, folgen im Wechsel mit ihrer Auffrischung die übrigen Karten im Hintergrund, auch noch LIVE_BACK_S nach dem Schließen.
  // Liefert false, wenn gerade alles frisch ist
  struct Job { int node, trip; uint32_t from; bool back; };   // back: fürs Hintergrundladen
  bool next(Job& job, uint32_t now) const;
  void url(char* out, size_t size, const Job& job) const;
  bool board(const Job& job, const char* json, size_t len, uint32_t now, JsonAlloc* mem);   // false = Antwort unlesbar
  bool trip(const Job& job, const char* json, size_t len, uint32_t now, JsonAlloc* mem);
  // {"t":Zeit,"u":höchste uid,"k":[Knoten],"d":[…]}, Zeiten in Minuten seit 1970. Fahrten mit uid > since vollständig:
  // [uid,Ausfall,erster Halt,[Minute,Verspätung,…],"Minute:Gleis,Minute:Gleis!,…" (! = geändert),Linie,Knoten,Abfahrt,"Ziel"]; schon bekannte nur, wenn sie im Bild sind, und ohne die letzten vier
  size_t json(char* out, size_t size, uint32_t since, uint32_t now) const;
  int  count() const { return n_; }
  const LiveTrip& operator[](int i) const { return t_[i]; }

 private:
  void prune(uint32_t now);
  bool same(int a, int b) const;                             // dieselbe Fahrt, an zwei Knoten gesehen
  void copyRun(int to, int from);                            // Fahrtverlauf übernehmen
  void drop(uint32_t now);
  LiveTrip* t_ = nullptr;
  int       n_ = 0;
  static constexpr int NODES = LIVE_NODE_COUNT + LIVE_BUS_NODES;
  int  nodeFor(int group, bool back, bool minor, uint32_t now, uint32_t& from) const;
  bool running(const LiveTrip& t, int group, uint32_t now) const;
  void move(int to, int from) { if (to != from) { t_[to] = t_[from]; key_[to] = key_[from]; } }
  uint32_t  uid_ = 0, openAt_ = 0;
  bool      boardLast_ = false, backLast_ = false;
  uint32_t  key_[LIVE_MAX] = {};                             // Kurzfassung von ref und code, damit das Suchen schnell geht
  uint32_t  until_[NODES] = {};                              // bis hierhin sind die Abfahrten des Knotens bekannt
  struct { uint32_t since, to, at; uint16_t rank; } bus_[LIVE_BUS_NODES] = {};   // gewünschte Zeitspanne, zuletzt gewünscht
  uint32_t  groupAt_[LIVE_GROUPS] = {};
};
constexpr uint32_t LIVE_WANT_S = 45;                         // so lange nach dem letzten Abruf der Karte wird noch gefragt
constexpr uint32_t LIVE_FRESH_S = 90;                        // so lange gilt ein Fahrtverlauf als frisch
constexpr uint32_t LIVE_BACK_S = 900;                        // so lange nach dem Schließen lädt das Board im Hintergrund weiter
constexpr uint32_t LIVE_BACK_FRESH_S = 600;                  // dort genügt ein älterer Stand
