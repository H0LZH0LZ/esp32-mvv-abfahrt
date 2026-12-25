// Farben der Münchner Linien (Farbwerte aus der Sammlung Traewelling/line-colors).
// Keine Logos: nur Farbfläche und Liniennummer.
#pragma once
#include "draw.h"
#include "model.h"

struct LineColor { uint16_t bg, bg2, fg; };   // bg2 != bg: zweifarbige Linie (U7, U8)
LineColor lineColor(const char* line, uint8_t mode);
