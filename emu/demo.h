// BEISPIELDATEN, keine echten Fahrpläne: simulierte Zeiten für Demo, Vorschaubilder und Tests.
// Rechnet zu jeder Zeit dieselben Abfahrten aus, samt Verspätungen und Ausfällen.
#pragma once
#include "../firmware/core/model.h"
// Linien einer weiteren Haltestelle (Demo: aus web/haltestellen.json). Ersetzt frühere Angaben zu stopId
void demoClear(const char* stopId);
void demoAdd(const char* stopId, const char* line, const char* dest, const char* platform, uint8_t mode, uint16_t every, uint16_t offset);
int demoDepartures(const char* stopId, uint32_t now, Departure* out, int max);
