// Holt Abfahrten und Suchergebnisse, läuft als eigener Task neben Anzeige und Weboberfläche.
#pragma once
#include <Arduino.h>
#include "core/model.h"
namespace feed {
void begin();
bool startSearch(const String& query);          // false, wenn noch eine läuft
bool searching();
int  results(FoundStop* out, bool& failed);     // höchstens MAX_FOUND_STOPS
struct State { int httpCode; uint32_t bytes, tookMs, failures, nextIn; };
State state();
}
