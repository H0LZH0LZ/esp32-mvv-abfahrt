// Protokoll: letzte Meldungen für die Weboberfläche, dazu auf der seriellen Konsole.
#pragma once
#include <Arduino.h>
void   logf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
String logText();            // älteste zuerst, eine Meldung je Zeile
