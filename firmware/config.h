// Feste Vorgaben. Was man im Betrieb ändern kann, steht in core/settings.h.
#pragma once
#include <stdint.h>

#define FIRMWARE_VERSION "0.6.7"
// Grundversion, die letzte Stelle zählt der Bau selbst hoch: tools/version.py
#ifdef BUILD_VERSION
#define VERSION_TEXT_(x) #x
#define VERSION_TEXT(x) VERSION_TEXT_(x)
#undef FIRMWARE_VERSION
#define FIRMWARE_VERSION VERSION_TEXT(BUILD_VERSION)
#endif

static constexpr const char* AP_NAME  = "MVV-Abfahrt";    // Setup-WLAN
static constexpr const char* HOSTNAME = "mvv-abfahrt";    // http://mvv-abfahrt.local

static constexpr uint32_t FRAME_MS   = 33;                // 30 Bilder/s
static constexpr uint32_t FETCH_S    = 30;                // Abstand der Abfragen, nicht kleiner machen
static constexpr uint32_t FETCH_MAX_S = 600;              // größter Abstand nach Fehlern
static constexpr uint32_t LIVE_GAP_MS = 250;              // Karte offen: Pause zwischen zwei Live-Abfragen
static constexpr uint32_t LIVE_BACK_GAP_MS = 400;         // dieselbe Pause beim Laden im Hintergrund
static constexpr int      FETCH_LIMIT = 30;                // Abfahrten je Abfrage (etwa 50 KB)

// Tasten, Zeiten in ms
static constexpr uint32_t BTN_DEBOUNCE_MS  = 30;
static constexpr uint32_t BTN_LONG_MS      = 700;
static constexpr uint32_t BTN_VERY_LONG_MS = 700;         // lang löst schon beim Halten aus
static constexpr uint32_t BTN_DOUBLE_MS    = 0;           // kein Doppelklick, kurzer Druck wirkt sofort
