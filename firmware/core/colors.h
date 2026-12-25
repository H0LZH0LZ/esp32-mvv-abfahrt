// Farben der Münchner Linien, abgelesen aus den Netzplänen 2027 des MVV (Schnellbahn und Tram);
// nur Tram 29 aus der Sammlung Traewelling/line-colors.
// Keine Logos: nur Farbfläche und Liniennummer.
#pragma once
#include "draw.h"
#include "model.h"

struct LineColor { uint16_t bg, bg2, fg; };   // bg2 != bg: zweifarbige Linie (U7, U8), diagonal geteilt
LineColor lineColor(const char* line, uint8_t mode);
