// Datenquellen: aus der Antwort des Servers werden Abfahrten. Jede Quelle besteht aus einer Adresse
// und einer Auswertung; eine weitere (z. B. TRIAS) kommt als neue Zeile in SOURCES (parse.cpp) dazu.
#pragma once
#include <ArduinoJson.h>
#include "model.h"

using JsonAlloc = ArduinoJson::Allocator;

struct Source {
  const char* name;
  void (*depUrl)(char* out, size_t size, const char* stopId, int limit);
  int  (*depParse)(const char* json, size_t len, Departure* out, int max, JsonAlloc* mem);   // -1 = unbrauchbar
  void (*findUrl)(char* out, size_t size, const char* query);
  int  (*findParse)(const char* json, size_t len, FoundStop* out, int max, JsonAlloc* mem);
};
extern const Source SOURCES[];
constexpr int SOURCE_COUNT = 2;

bool validStopId(const char* id);                    // nur Zeichen, die unverändert in eine Adresse dürfen
bool matches(const Departure& d, const Stop& s);     // Filter der Haltestelle: Verkehrsmittel, Linien, Richtungen
void copyText(char* out, size_t size, const char* in);   // schneidet nie mitten in einem UTF-8-Zeichen ab
