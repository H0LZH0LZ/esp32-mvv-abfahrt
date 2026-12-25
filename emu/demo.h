// BEISPIELDATEN, keine echten Fahrpläne: erfundene Takte für Demo, Vorschaubilder und Tests.
// Rechnet zu jeder Zeit dieselben Abfahrten aus, samt Verspätungen und Ausfällen.
#pragma once
#include "../firmware/core/model.h"
int demoDepartures(const char* stopId, uint32_t now, Departure* out, int max);
