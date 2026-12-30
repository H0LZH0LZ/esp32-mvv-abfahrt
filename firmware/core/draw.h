// Zeichnen in einen RGB565-Bildspeicher (320x170). Kennt weder WLAN noch Arduino.
#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr int LCD_W = 320, LCD_H = 170;

constexpr uint16_t rgb(uint32_t c) {
  return uint16_t(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

struct Glyph { uint16_t cp; uint8_t w, h; int8_t x, y; uint16_t adv; uint32_t off; };   // adv in 1/16 Pixel
struct Font  { const Glyph* glyphs; const uint8_t* data; uint16_t count; uint8_t cap; };  // cap = Versalhöhe

extern const Font FONT_M13, FONT_M16, FONT_M20, FONT_M24, FONT_B16, FONT_B18, FONT_B20, FONT_N20, FONT_N24;

uint16_t mix(uint16_t a, uint16_t b, int alpha);   // alpha 0..255: Anteil von b

class Canvas {
public:
  explicit Canvas(uint16_t* p) : px(p) {}
  void clip(int x0, int y0, int x1, int y1);       // x1, y1 ausschließlich
  void unclip() { clip(0, 0, LCD_W, LCD_H); }
  void fill(int x, int y, int w, int h, uint16_t c);
  void round(int x, int y, int w, int h, int r, uint16_t c);
  // Dreieck unten rechts: Diagonale von links unten nach rechts oben
  void corner(int x, int y, int w, int h, uint16_t c);
  // blendet w Spalten zum Hintergrund aus, right: nach rechts, sonst nach links
  void fade(int x, int y, int w, int h, uint16_t bg, bool right);
  // Grundlinie bei y; liefert die Breite
  int  text(int x, int y, const char* s, const Font& f, uint16_t c);
  static int width(const char* s, const Font& f);

private:
  uint16_t* px;
  int cx0 = 0, cy0 = 0, cx1 = LCD_W, cy1 = LCD_H;
};
