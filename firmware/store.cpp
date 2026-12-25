#include "store.h"
#include <Preferences.h>
#include <nvs_flash.h>
#include "core/parse.h"

namespace store {
static void toJson(JsonObject o, const Stop& s) {
  o["id"] = s.id; o["name"] = s.name; o["modes"] = s.modes; o["lines"] = s.lines; o["dirs"] = s.dirs; o["walk"] = s.walk;
}

static bool fromJson(JsonObject o, Stop& s) {
  const char* id = o["id"] | "";
  const char* name = o["name"] | "";
  if (!validStopId(id) || !*name) return false;
  s = {};
  copyText(s.id, sizeof(s.id), id);
  copyText(s.name, sizeof(s.name), name);
  copyText(s.lines, sizeof(s.lines), o["lines"] | "");
  copyText(s.dirs, sizeof(s.dirs), o["dirs"] | "");
  s.modes = uint8_t((o["modes"] | int(ALL_MODES)) & ALL_MODES);
  if (!s.modes) s.modes = ALL_MODES;
  s.walk = uint8_t(constrain(o["walk"] | 0, 0, 60));
  return true;
}

String stopsJson(const Tafel& t) {
  JsonDocument d;
  JsonArray a = d["stops"].to<JsonArray>();
  for (int i = 0; i < t.stopCount(); i++) toJson(a.add<JsonObject>(), t.stop(i));
  d["cur"] = t.current();
  String s;
  serializeJson(d, s);
  return s;
}

bool parseStops(const String& json, Stop* out, int& n) {
  JsonDocument d;
  n = 0;
  if (deserializeJson(d, json) != DeserializationError::Ok || !d.is<JsonArray>() || d.size() > MAX_STOPS) return false;
  for (JsonVariant v : d.as<JsonArray>()) if (!fromJson(v.as<JsonObject>(), out[n++])) return false;
  return true;
}

void load(Tafel& t) {
  Preferences p;
  p.begin("mvv-set");
  for (int i = 0; i < PARAM_COUNT; i++) t.cfg.set(i, p.getShort(PARAMS[i].key, PARAMS[i].def));
  p.end();
  p.begin("mvv-stops");
  Stop s[MAX_STOPS];
  int n = 0;
  for (int i = 0; i < min<int>(p.getUChar("n", 0), MAX_STOPS); i++) {
    JsonDocument d;
    if (deserializeJson(d, p.getString(("s" + String(i)).c_str(), "")) == DeserializationError::Ok && fromJson(d.as<JsonObject>(), s[n])) n++;
  }
  p.end();
  t.setStops(s, n);
}

void saveParam(int i, int v) {
  Preferences p;
  p.begin("mvv-set");
  p.putShort(PARAMS[i].key, int16_t(v));
  p.end();
}

void saveStops(const Tafel& t) {
  Preferences p;
  p.begin("mvv-stops");
  p.clear();
  for (int i = 0; i < t.stopCount(); i++) {
    JsonDocument d;
    toJson(d.to<JsonObject>(), t.stop(i));
    String s;
    serializeJson(d, s);
    p.putString(("s" + String(i)).c_str(), s);
  }
  p.putUChar("n", uint8_t(t.stopCount()));
  p.end();
}

void wipe() {
  nvs_flash_erase();
  nvs_flash_init();
}
}  // namespace store
