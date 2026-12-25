// Gemeinsamer Zustand der drei Tasks: Zeichnen (loop, Kern 1), Web und WLAN (Kern 0), Abfragen (Kern 0).
// Jeder Zugriff auf tafel nur mit Lock.
#pragma once
#include <Arduino.h>
#include "core/tafel.h"

extern Tafel*            tafel;
extern uint16_t*         frame;        // letztes Bild, RGB565
extern SemaphoreHandle_t appMutex;

struct Lock {
  Lock()  { xSemaphoreTakeRecursive(appMutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(appMutex); }
};

uint32_t utcNow();                     // 0, solange die Uhrzeit unbekannt ist
void     settingChanged(int param);    // wirkt sofort, gespeichert wird kurz danach
void     stopsChanged();
void     requestAp();                  // Setup-WLAN öffnen (macht der Web-Task)
bool     takeApRequest();
float    framesPerSecond();
void*    bigAlloc(size_t n);           // PSRAM
