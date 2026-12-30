#include "draw.h"
#include <math.h>
#include "fonts.h"
#include "utf8.h"

const Font FONT_M13 = M13, FONT_M16 = M16, FONT_M20 = M20, FONT_M24 = M24, FONT_B16 = B16, FONT_B18 = B18, FONT_B20 = B20, FONT_N20 = N20, FONT_N24 = N24;

uint16_t mix(uint16_t a, uint16_t b, int alpha) {
  const uint32_t k = uint32_t(alpha + 4) >> 3;     // 0..32
  const uint32_t x = (a | uint32_t(a) << 16) & 0x07E0F81F, y = (b | uint32_t(b) << 16) & 0x07E0F81F;
  const uint32_t r = ((x * (32 - k) + y * k) >> 5) & 0x07E0F81F;
  return uint16_t(r | r >> 16);
}

void Canvas::clip(int x0, int y0, int x1, int y1) {
  cx0 = x0 < 0 ? 0 : x0; cy0 = y0 < 0 ? 0 : y0;
  cx1 = x1 > LCD_W ? LCD_W : x1; cy1 = y1 > LCD_H ? LCD_H : y1;
}

void Canvas::fill(int x, int y, int w, int h, uint16_t c) {
  const int x0 = x < cx0 ? cx0 : x, x1 = x + w > cx1 ? cx1 : x + w;
  const int y0 = y < cy0 ? cy0 : y, y1 = y + h > cy1 ? cy1 : y + h;
  for (int j = y0; j < y1; j++) {
    uint16_t* p = px + j * LCD_W;
    for (int i = x0; i < x1; i++) p[i] = c;
  }
}

void Canvas::round(int x, int y, int w, int h, int r, uint16_t c) {
  fill(x + r, y, w - 2 * r, h, c);
  for (int j = 0; j < h; j++) {
    const int  row  = y + j;
    const bool edge = j < r || j >= h - r;
    if (row < cy0 || row >= cy1) continue;
    for (int i = 0; i < r; i++) {
      int a = 255;
      if (edge) {
        const float dx = r - i - 0.5f, dy = j < r ? r - j - 0.5f : j - (h - r) + 0.5f;
        const float d = r - sqrtf(dx * dx + dy * dy) + 0.5f;
        a = d <= 0 ? 0 : d >= 1 ? 255 : int(d * 255);
      }
      if (!a) continue;
      const int xs[2] = {x + i, x + w - 1 - i};
      for (int xx : xs)
        if (xx >= cx0 && xx < cx1) { uint16_t& p = px[row * LCD_W + xx]; p = mix(p, c, a); }
    }
  }
}

void Canvas::corner(int x, int y, int w, int h, uint16_t c) {
  for (int j = 0; j < h; j++) {
    if (y + j < cy0 || y + j >= cy1) continue;
    const float edge = w * (1 - (j + 0.5f) / h);     // links davon bleibt die erste Farbe
    for (int i = int(edge); i < w; i++) {
      if (x + i < cx0 || x + i >= cx1) continue;
      const float a = i + 1 - edge;
      uint16_t& p = px[(y + j) * LCD_W + x + i];
      p = a >= 1 ? c : mix(p, c, int(a * 255));
    }
  }
}

void Canvas::fade(int x, int y, int w, int h, uint16_t bg, bool right) {
  for (int j = y < cy0 ? cy0 : y; j < y + h && j < cy1; j++)
    for (int i = 0; i < w; i++) {
      if (x + i < cx0 || x + i >= cx1) continue;
      uint16_t& p = px[j * LCD_W + x + i];
      p = mix(p, bg, 255 * (right ? i + 1 : w - i) / (w + 1));
    }
}

static const Glyph* find(const Font& f, uint32_t cp) {
  int lo = 0, hi = f.count - 1;
  while (lo <= hi) {
    const int m = (lo + hi) / 2;
    if (f.glyphs[m].cp == cp) return &f.glyphs[m];
    if (f.glyphs[m].cp < cp) lo = m + 1; else hi = m - 1;
  }
  return cp == '?' ? nullptr : find(f, '?');
}

int Canvas::width(const char* s, const Font& f) {
  int w = 0;
  while (uint32_t cp = nextCodepoint(s)) if (const Glyph* g = find(f, cp)) w += g->adv;
  return (w + 15) >> 4;
}

int Canvas::text(int x, int y, const char* s, const Font& f, uint16_t c) {
  int pen = x * 16 + 8;
  while (uint32_t cp = nextCodepoint(s)) {
    const Glyph* g = find(f, cp);
    if (!g) continue;
    const int gx = (pen >> 4) + g->x, gy = y + g->y;
    const uint8_t* d = f.data + g->off;
    if (gx < cx1 && gx + g->w > cx0)
      for (int j = 0, k = 0; j < g->h; j++)
        for (int i = 0; i < g->w; i++, k++) {
          const int a = k & 1 ? d[k >> 1] & 15 : d[k >> 1] >> 4;
          if (!a) continue;
          const int xx = gx + i, yy = gy + j;
          if (xx < cx0 || xx >= cx1 || yy < cy0 || yy >= cy1) continue;
          uint16_t& p = px[yy * LCD_W + xx];
          p = a == 15 ? c : mix(p, c, a * 17);
        }
    pen += g->adv;
  }
  return (pen >> 4) - x;
}
