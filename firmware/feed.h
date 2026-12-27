// Holt Abfahrten und Suchergebnisse, läuft als eigener Task neben Anzeige und Weboberfläche.
#pragma once
#include <Arduino.h>
#include "core/model.h"
namespace feed {
void begin();
bool startSearch(const String& query);          // false, wenn noch eine läuft
bool searching();
int  results(FoundStop* out, bool& failed);     // höchstens MAX_FOUND_STOPS
size_t liveJson(char* out, size_t size, uint8_t groups, const char* uids, const char* buses, uint32_t since);   // Live-Fahrzeuge der Karte (core/live.h); der Aufruf hält die Abfragen am Laufen
struct State { int httpCode; uint32_t bytes, tookMs, failures, nextIn; };
State state();
}
