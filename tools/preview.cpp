// Schreibt Bilder der Tafel als PPM: preview <ordner>. Aufruf über tools/make_images.py.
#include <stdio.h>
#include <string>
#include <string.h>
#include "../emu/demo.h"
#include "../firmware/core/tafel.h"
#include "../firmware/core/zeit.h"

static uint16_t px[LCD_W * LCD_H];
static std::string dir;
static void save(const char* name) {
  FILE* f = fopen((dir + "/" + name + ".ppm").c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (uint16_t p : px) {
    const uint8_t r = p >> 11, g = p >> 5 & 63, b = p & 31;
    fputc(r << 3 | r >> 2, f); fputc(g << 2 | g >> 4, f); fputc(b << 3 | b >> 2, f);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  dir = argc > 1 ? argv[1] : ".";
  static Tafel t;
  static Departure d[MAX_DEPS];
  const Stop stops[] = {{"de:09162:2", "Marienplatz", ALL_MODES, "", "", 0}, {"de:09162:1", "Sendlinger Tor", ALL_MODES, "", "", 4},
                        {"de:09178:2680", "Freising", ALL_MODES, "", "", 0}};
  uint32_t now = utcFromCivil(2026, 12, 21, 7, 41, 20), ms = 10000;
  auto feed = [&] { for (const Stop& s : stops) t.setDepartures(s.id, d, demoDepartures(s.id, now, d, MAX_DEPS), now); };
  t.net.online = true;
  strcpy(t.net.ssid, "Zuhause"); strcpy(t.net.ip, "192.168.178.42"); strcpy(t.net.host, "mvv-abfahrt-1");
  t.setStops(stops, 3);
  feed();
  char n[64];
  for (int style = 0; style < 2; style++) for (int rows = 4; rows < 6; rows++) for (int s = 0; s < 3; s++) {
    t.cfg.set(P_STYLE, style); t.cfg.set(P_ROWS, rows); t.cfg.set(P_LANG, 0);
    t.select(s, ms); t.render(px, now, ms += 1000);
    snprintf(n, sizeof(n), "v%d-%d-%d", style, rows, s); save(n);
  }
  t.cfg.reset();
  for (int style = 0; style < 2; style++) {
    auto shot = [&](const char* k) { t.select(t.current(), ms); t.render(px, now, ms += 1000); snprintf(n, sizeof(n), "z%d-%s", style, k); save(n); };
    t.cfg.set(P_STYLE, style); t.select(0, ms);
    t.cfg.set(P_LANG, 1); shot("en"); t.cfg.set(P_LANG, 0);
    t.cfg.set(P_CLOCK, 1); shot("uhrzeit"); t.cfg.set(P_CLOCK, 0);
    t.keyShort(now, ms); shot("filter"); t.select(1, ms); t.select(0, ms);
    now += 240; t.net.online = false; shot("alt"); now += 7200; shot("kein-wlan");
    t.net.online = true; t.setFault("de:09162:2", Fault::Server); shot("keine-daten");
    t.setDepartures("de:09162:2", d, 0, now); shot("keine-abfahrten");
    now -= 7440; feed();
    t.net.ap = true; t.bootLong(ms); shot("info"); t.bootShort(now, ms); t.net.ap = false;
    t.setStops(stops, 0); shot("keine-haltestelle"); t.setStops(stops, 3); feed();
  }
  // Bildfolge für das GIF: zwei Minuten, zehnfach gerafft
  t.cfg.reset(); t.select(0, ms);
  for (int i = 0; i < 120; i++) { now += 1; if (i % 30 == 0) feed(); t.render(px, now, ms += 100); snprintf(n, sizeof(n), "g%03d", i); save(n); }
}
