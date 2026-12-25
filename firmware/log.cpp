#include "log.h"
#include <stdarg.h>
#include "core/zeit.h"

namespace {
constexpr int LINES = 60;
char  lines[LINES][120];
int   head = 0, count = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
}

void logf(const char* fmt, ...) {
  char t[120];
  const time_t now = time(nullptr);
  int n;
  if (now > 1700000000) {
    char c[6];
    formatClock(uint32_t(now), c);
    n = snprintf(t, sizeof(t), "%s:%02d  ", c, int(now % 60));
  } else {
    n = snprintf(t, sizeof(t), "+%lu s  ", millis() / 1000);
  }
  va_list a;
  va_start(a, fmt);
  vsnprintf(t + n, sizeof(t) - n, fmt, a);
  va_end(a);
  Serial.println(t);
  portENTER_CRITICAL(&mux);
  memcpy(lines[head], t, sizeof(t));
  head = (head + 1) % LINES;
  if (count < LINES) count++;
  portEXIT_CRITICAL(&mux);
}

String logText() {
  String out;
  out.reserve(count * 60);
  const int n = count, first = (head - n + LINES) % LINES;
  for (int i = 0; i < n; i++) {
    char t[120];
    portENTER_CRITICAL(&mux);
    memcpy(t, lines[(first + i) % LINES], sizeof(t));
    portEXIT_CRITICAL(&mux);
    t[sizeof(t) - 1] = 0;
    out += t;
    out += '\n';
  }
  return out;
}
