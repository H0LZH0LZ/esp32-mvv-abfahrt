// MVV-Abfahrtstafel für das LILYGO T-Display-S3 (ESP32-S3, 1,9"-Display 320x170).
// Privates Projekt, kein offizielles Angebot von MVV oder MVG.
//
//   core/       Zeichnen, Auswertung der Daten, Bedienung; ohne Arduino, läuft auch am PC und im Browser
//   feed.cpp    Abfragen (eigener Task)      web.cpp    Weboberfläche und WLAN (eigener Task)
//   store.cpp   dauerhaft speichern          net.cpp    WLAN-Netze, Setup-WLAN
//
// BOOT kurz: nächste Haltestelle · lang: WLAN-Info, Setup-WLAN öffnen
// KEY  kurz: Filter              · lang: Display dunkel
#include <Arduino.h>
#include <esp_sntp.h>
#include <new>
#include "app.h"
#include "button.h"
#include "config.h"
#include "feed.h"
#include "lgfx_config.h"
#include "log.h"
#include "store.h"
#include "web.h"

Tafel*            tafel = nullptr;
uint16_t*         frame = nullptr;
SemaphoreHandle_t appMutex = nullptr;

static LGFX     lcd;
static Button   bootButton(board::BTN_BOOT), keyButton(board::BTN_KEY);
static uint32_t unsaved = 0;                  // geänderte Einstellungen, ein Bit je Param
static bool     stopsUnsaved = false;
static uint32_t changedAt = 0;
static volatile bool  apWanted = false;
static volatile float fps = 0;

void*    bigAlloc(size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM); }
uint32_t utcNow() { const time_t t = time(nullptr); return t > 1700000000 ? uint32_t(t) : 0; }
float    framesPerSecond() { return fps; }
void     requestAp() { apWanted = true; }
bool     takeApRequest() { const bool w = apWanted; apWanted = false; return w; }

void settingChanged(int i) {
  unsaved |= 1u << i;
  changedAt = millis();
  if (i == P_SOURCE) tafel->dropData();
}
void stopsChanged() { stopsUnsaved = true; changedAt = millis(); }

// Erst speichern, wenn 1,5 s Ruhe ist: beim Schieben eines Reglers kommen viele Werte
static void saveChanges(uint32_t ms) {
  if ((!unsaved && !stopsUnsaved) || ms - changedAt < 1500) return;
  for (int i = 0; i < PARAM_COUNT; i++) if (unsaved >> i & 1) store::saveParam(i, tafel->cfg[i]);
  if (stopsUnsaved) store::saveStops(*tafel);
  unsaved = 0;
  stopsUnsaved = false;
}

// In jedem Durchlauf abfragen, nicht nur je Bild: Sonst ginge ein sehr kurzer Druck verloren
static void buttons(uint32_t ms) {
  const ButtonEvent boot = bootButton.poll(ms), key = keyButton.poll(ms);
  if (boot == ButtonEvent::None && key == ButtonEvent::None) return;
  Lock l;
  const uint32_t now = utcNow();
  if (boot == ButtonEvent::Short) tafel->bootShort(now, ms);
  else if (boot != ButtonEvent::None) { requestAp(); tafel->bootLong(ms); }
  if (key == ButtonEvent::Short) tafel->keyShort(now, ms);
  else if (key != ButtonEvent::None) tafel->keyLong(now, ms);
}

void setup() {
  Serial.begin(115200);
  pinMode(board::LCD_POWER, OUTPUT);          // Display-Versorgung einschalten
  digitalWrite(board::LCD_POWER, HIGH);
  appMutex = xSemaphoreCreateRecursiveMutex();

  lcd.init();
  lcd.setRotation(1);
  lcd.fillScreen(TFT_BLACK);
  frame = static_cast<uint16_t*>(bigAlloc(LCD_W * LCD_H * 2));
  void* mem = bigAlloc(sizeof(Tafel));
  if (!frame || !mem) {                       // ohne PSRAM geht nichts, sagen statt schweigen
    lcd.setBrightness(200);
    lcd.setTextColor(TFT_WHITE);
    lcd.setTextSize(2);
    lcd.drawString("Kein PSRAM gefunden", 10, 70);
    for (;;) { Serial.println("FEHLER: kein PSRAM"); delay(5000); }
  }
  tafel = new (mem) Tafel;
  store::load(*tafel);

  bootButton.begin();
  keyButton.begin();
  logf("Firmware " FIRMWARE_VERSION ", %d Haltestellen", tafel->stopCount());
  web::begin();
  feed::begin();
  configTime(0, 0, "ptbtime1.ptb.de", "pool.ntp.org", "time.google.com");   // UTC, Ortszeit rechnet core/zeit.cpp
}

void loop() {
  static uint32_t lastFrame = 0, frames = 0, since = 0;
  static int light = -1, flip = -1;
  const uint32_t ms = millis();
  buttons(ms);
  if (ms - lastFrame < FRAME_MS) { delay(2); return; }
  lastFrame = ms;
  int want, turn;
  {
    Lock l;
    const uint32_t now = utcNow();
    saveChanges(ms);
    tafel->render(frame, now, ms);
    want = tafel->brightness(now, ms);
    turn = tafel->cfg[P_FLIP];
  }
  if (turn != flip) { flip = turn; lcd.setRotation(turn ? 3 : 1); }
  if (want) lcd.pushImage(0, 0, LCD_W, LCD_H, reinterpret_cast<const lgfx::rgb565_t*>(frame));
  if (want != light) { light = want; lcd.setBrightness(uint8_t(255 * want / 100)); }

  frames++;
  if (ms - since >= 5000) { fps = frames * 1000.0f / (ms - since); frames = 0; since = ms; }
}
