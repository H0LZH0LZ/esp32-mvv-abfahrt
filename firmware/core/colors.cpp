#include "colors.h"
#include <string.h>

struct Row { uint8_t mode; const char* line; uint32_t bg, fg; };
// Weiße Fläche (16, 28, 29): Rand und Zahl in der Linienfarbe
static const Row ROWS[] = {
  {M_SBAHN, "S1", 0x15BAE7, 0xFFFFFF}, {M_SBAHN, "S2", 0x76B82A, 0xFFFFFF}, {M_SBAHN, "S3", 0x951B81, 0xFFFFFF},
  {M_SBAHN, "S4", 0xE3061B, 0xFFFFFF}, {M_SBAHN, "S5", 0x00527F, 0xFFFFFF}, {M_SBAHN, "S6", 0x008D58, 0xFFFFFF},
  {M_SBAHN, "S7", 0x892E23, 0xFFFFFF}, {M_SBAHN, "S8", 0x000000, 0xFFCC00}, {M_SBAHN, "S20", 0xEA516D, 0xFFFFFF},
  {M_UBAHN, "U1", 0x52822F, 0xFFFFFF}, {M_UBAHN, "U2", 0xC20731, 0xFFFFFF}, {M_UBAHN, "U3", 0xEC6725, 0xFFFFFF},
  {M_UBAHN, "U4", 0x00A984, 0xFFFFFF}, {M_UBAHN, "U5", 0xBC7A00, 0xFFFFFF}, {M_UBAHN, "U6", 0x0065AE, 0xFFFFFF},
  {M_TRAM, "12", 0x96368B, 0xFFFFFF}, {M_TRAM, "14", 0xE5007D, 0xFFFFFF}, {M_TRAM, "16", 0xFFFFFF, 0x0065AE},
  {M_TRAM, "17", 0x8B563E, 0xFFFFFF}, {M_TRAM, "18", 0x13A538, 0xFFFFFF}, {M_TRAM, "19", 0xE30613, 0xFFFFFF},
  {M_TRAM, "20", 0x16BAE7, 0xFFFFFF}, {M_TRAM, "21", 0xBC7A00, 0xFFFFFF}, {M_TRAM, "23", 0xBCCF00, 0xFFFFFF},
  {M_TRAM, "25", 0xF1919C, 0xFFFFFF}, {M_TRAM, "27", 0xF7A600, 0xFFFFFF}, {M_TRAM, "28", 0xFFFFFF, 0xF7A600},
  {M_TRAM, "29", 0xFFFFFF, 0xEC1622},
};

LineColor lineColor(const char* line, uint8_t mode) {
  // U7 und U8 sind Verstärker auf zwei Stammlinien und tragen deren Farben
  if (mode == M_UBAHN && !strcmp(line, "U7")) return {rgb(0x52822F), rgb(0xC20731), 0xFFFF};
  if (mode == M_UBAHN && !strcmp(line, "U8")) return {rgb(0xC20731), rgb(0xEC6725), 0xFFFF};
  for (const Row& r : ROWS)
    if (r.mode == mode && !strcmp(r.line, line)) return {rgb(r.bg), rgb(r.bg), rgb(r.fg)};
  static const uint32_t BASE[MODE_COUNT] = {0x408335, 0x0065AE, 0xD82020, 0x005262, 0x36387D};
  // Alle übrigen Linien: Farbe des Verkehrsmittels, Nachtlinien dunkelblau
  const uint16_t c = rgb(line[0] == 'N' ? 0x1B2A5Cu : BASE[mode < MODE_COUNT ? int(mode) : int(M_BUS)]);
  return {c, c, 0xFFFF};
}
