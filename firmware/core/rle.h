// Lauflängenkodierung des Bildes für die Live-Ansicht im Browser: Anzahl (1 Byte), Farbe (RGB565, 2 Byte).
#pragma once
#include "draw.h"

constexpr size_t RLE_MAX = size_t(LCD_W) * LCD_H * 3;

static inline size_t rleEncode(const uint16_t* px, bool dark, uint8_t* out) {
  size_t n = 0;
  for (int i = 0; i < LCD_W * LCD_H; ) {
    const uint16_t c = dark ? 0 : px[i];
    int k = 1;
    while (k < 255 && i + k < LCD_W * LCD_H && (dark ? 0 : px[i + k]) == c) k++;
    out[n++] = uint8_t(k); out[n++] = uint8_t(c); out[n++] = uint8_t(c >> 8);
    i += k;
  }
  return n;
}
