// Einstellungen und Haltestellen dauerhaft im NVS.
#pragma once
#include <Arduino.h>
#include "core/tafel.h"
namespace store {
void load(Tafel& t);
void saveParam(int param, int value);
void saveStops(const Tafel& t);
void wipe();                           // Werkszustand, samt WLAN
String stopsJson(const Tafel& t);
bool   parseStops(const String& json, Stop* out, int& n);   // prüft alle Felder
}
