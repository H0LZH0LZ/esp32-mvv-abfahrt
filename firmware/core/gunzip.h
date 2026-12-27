// Entpackt eine gzip-Antwort (RFC 1951/1952). Der MVV schickt gepackt rund ein Fünfzehntel der Bytes.
#pragma once
#include <stddef.h>
#include <stdint.h>

inline bool isGzip(const uint8_t* p, size_t n) { return n > 18 && p[0] == 0x1F && p[1] == 0x8B; }
int gunzip(const uint8_t* in, size_t n, uint8_t* out, size_t max);      // Länge oder -1: beschädigt oder zu lang
