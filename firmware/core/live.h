// Live-Regiozüge für die Fahrplankarte im Gerät: Verspätungen an wenigen Knotenbahnhöfen einsammeln.
// Die Karte rechnet die Lage der Züge aus dem Fahrplan aus und verschiebt sie um diese Verspätung.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "model.h"

struct LiveNode { const char* id; const char* name; };      // name wie in web/karte-daten.json (prüft tools/gen_pages.py)
extern const LiveNode LIVE_NODES[];
constexpr int LIVE_NODE_COUNT = 23;
constexpr int LIVE_DEPS  = 60;                               // Abfahrten je Abfrage
constexpr int LIVE_MAX   = 700;                              // gemerkte Züge über alle Knoten
constexpr size_t LIVE_JSON = 48 * 1024;

struct LiveTrain {
  char     line[12];
  char     dest[28];
  uint32_t planned;                                          // UTC, geplante Abfahrt am Knoten
  int16_t  delay;                                            // Minuten, auch negativ
  uint8_t  node;
  bool     cancelled;
};

class LiveTable {
 public:
  void attach(LiveTrain* memory) { t_ = memory; n_ = 0; }
  void update(int node, const Departure* deps, int n, uint32_t now);
  // {"t":Zeit,"k":[Knoten],"a":[Alter der Daten in Sekunden, -1 = noch keine],"d":[[Linie,Knoten,Abfahrt,Verspätung,Ausfall,"Ziel"],…]}
  size_t json(char* out, size_t size, uint32_t now) const;
  int  count() const { return n_; }
  uint32_t fetchedAt(int node) const { return at_[node]; }
  const LiveTrain& operator[](int i) const { return t_[i]; }

 private:
  LiveTrain* t_ = nullptr;
  int        n_ = 0;
  uint32_t   at_[LIVE_NODE_COUNT] = {};
};

// Nur Züge, ab einer halben Stunde vor now: Verspätete stehen noch unter ihrer geplanten Zeit
void liveUrl(char* out, size_t size, int node, uint32_t now);
