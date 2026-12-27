// Zeitrechnung ohne Betriebssystem: UTC intern, Ortszeit für Mitteleuropa mit Sommerzeit.
#pragma once
#include <stdint.h>

uint32_t utcFromCivil(int year, int month, int day, int hour, int min, int sec);
void     civilFromUtc(uint32_t utc, int& year, int& month, int& day);
// "2026-12-25T23:29:00Z" oder mit "+01:00"; 0 bei ungültigem Text
uint32_t parseIso(const char* s);
int      localOffset(uint32_t utc);       // Sekunden: 3600 im Winter, 7200 im Sommer
int      localMinutes(uint32_t utc);      // Minuten seit Mitternacht, Ortszeit
void     formatClock(uint32_t utc, char out[6]);   // "HH:MM"
