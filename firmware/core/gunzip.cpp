#include "gunzip.h"
#include <string.h>

namespace {
constexpr int FAST = 9;                          // so viele Bits schlägt die Tabelle in einem Schritt nach

struct Bits {
  const uint8_t *p, *end;
  uint32_t hold = 0;
  int      n = 0;
  bool     bad = false;
  void fill() { while (n <= 24) { if (p < end) hold |= uint32_t(*p) << n; else if (p > end + 4) { bad = true; return; } p++; n += 8; } }
  uint32_t take(int k) { if (n < k) fill(); const uint32_t v = hold & ((1u << k) - 1); hold >>= k; n -= k; return v; }
};

struct Huffman {
  uint16_t count[16], symbol[288], fast[1 << FAST];          // fast: Zeichen << 4 | Länge, 0 = länger als FAST

  bool build(const uint8_t* len, int n) {
    memset(count, 0, sizeof(count));
    memset(fast, 0, sizeof(fast));
    for (int i = 0; i < n; i++) count[len[i]]++;
    count[0] = 0;
    uint16_t at[16], code = 0, next[16];
    at[1] = 0;
    int left = 1;
    for (int l = 1; l < 16; l++) {
      left = left * 2 - count[l];
      if (left < 0) return false;                            // mehr Codes, als es geben kann
      next[l] = code;
      code = uint16_t((code + count[l]) << 1);
      if (l < 15) at[l + 1] = uint16_t(at[l] + count[l]);
    }
    for (int i = 0; i < n; i++) {
      const int l = len[i];
      if (!l) continue;
      symbol[at[l]++] = uint16_t(i);
      const uint32_t c = next[l]++;
      if (l > FAST) continue;
      uint32_t r = 0;                                        // im Datenstrom steht der Code umgekehrt
      for (int b = 0; b < l; b++) r |= (c >> b & 1) << (l - 1 - b);
      for (; r < (1u << FAST); r += 1u << l) fast[r] = uint16_t(i << 4 | l);
    }
    return true;
  }
  int decode(Bits& b) const {
    if (b.n < 15) b.fill();
    const uint16_t f = fast[b.hold & ((1 << FAST) - 1)];
    if (f) { b.hold >>= f & 15; b.n -= f & 15; return f >> 4; }
    int code = 0, first = 0, index = 0;
    uint32_t h = b.hold;
    for (int l = 1; l < 16; l++, h >>= 1) {
      code |= int(h & 1);
      if (code - count[l] < first) { b.hold >>= l; b.n -= l; return symbol[index + code - first]; }
      index += count[l];
      first = (first + count[l]) << 1;
      code <<= 1;
    }
    return -1;
  }
};
struct Tables { Huffman lit, dist; };
}  // namespace

static int inflate(Bits& b, Tables& t, uint8_t* out, size_t max) {
  static const uint16_t LEN[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t  LEX[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t DST[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t  ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  size_t n = 0;
  for (bool last = false; !last;) {
    last = b.take(1);
    const uint32_t kind = b.take(2);
    if (kind == 3) return -1;
    if (kind == 0) {                                         // ungepackt
      b.take(b.n & 7);
      const uint32_t len = b.take(16), inv = b.take(16);
      if (b.bad || (len ^ 0xFFFF) != inv || n + len > max) return -1;
      for (uint32_t i = 0; i < len; i++) out[n++] = uint8_t(b.take(8));
      if (b.bad) return -1;
      continue;
    }
    uint8_t len[320] = {};
    int nl = 288, nd = 30;
    if (kind == 1) {
      for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      for (int i = 0; i < 30; i++) len[288 + i] = 5;
    } else {
      nl = int(b.take(5)) + 257; nd = int(b.take(5)) + 1;
      const int nc = int(b.take(4)) + 4;
      if (nl > 286 || nd > 30) return -1;
      uint8_t cl[19] = {};
      for (int i = 0; i < nc; i++) cl[ORDER[i]] = uint8_t(b.take(3));
      if (!t.lit.build(cl, 19)) return -1;
      for (int i = 0; i < nl + nd;) {
        const int s = t.lit.decode(b);
        if (s < 0 || b.bad) return -1;
        if (s < 16) { len[i++] = uint8_t(s); continue; }
        if (s == 16 && !i) return -1;
        const uint8_t v = s == 16 ? len[i - 1] : 0;
        int k = s == 16 ? 3 + int(b.take(2)) : s == 17 ? 3 + int(b.take(3)) : 11 + int(b.take(7));
        if (i + k > nl + nd) return -1;
        while (k--) len[i++] = v;
      }
    }
    if (!t.lit.build(len, nl) || !t.dist.build(len + nl, nd)) return -1;
    for (;;) {
      int s = t.lit.decode(b);
      if (s < 0 || b.bad) return -1;
      if (s < 256) { if (n >= max) return -1; out[n++] = uint8_t(s); continue; }
      if (s == 256) break;
      s -= 257;
      if (s >= 29) return -1;
      size_t k = LEN[s] + b.take(LEX[s]);
      const int d = t.dist.decode(b);
      if (d < 0 || d >= 30) return -1;
      const size_t back = DST[d] + b.take(d < 2 ? 0 : d / 2 - 1);
      if (b.bad || back > n || n + k > max) return -1;
      for (; k; k--, n++) out[n] = out[n - back];
    }
  }
  return int(n);
}

int gunzip(const uint8_t* in, size_t n, uint8_t* out, size_t max) {
  if (!isGzip(in, n) || in[2] != 8) return -1;
  const uint8_t flags = in[3];
  size_t at = 10;
  if (flags & 4) at += 2 + size_t(in[10] | in[11] << 8);
  for (int bit = 8; bit <= 16; bit *= 2) if (flags & bit) { while (at < n && in[at]) at++; at++; }     // Name, Kommentar
  if (flags & 2) at += 2;
  if (at + 8 >= n) return -1;
  Tables t;                                                  // rund 5 KB
  Bits b;
  b.p = in + at;
  b.end = in + n - 8;
  const int len = inflate(b, t, out, max);
  const uint8_t* e = in + n - 4;
  const uint32_t want = uint32_t(e[0]) | uint32_t(e[1]) << 8 | uint32_t(e[2]) << 16 | uint32_t(e[3]) << 24;
  return len >= 0 && uint32_t(len) == want ? len : -1;
}
