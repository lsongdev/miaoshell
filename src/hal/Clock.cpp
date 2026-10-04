#include "Clock.h"
#include "Wifi.h"
#include <Arduino.h>
#include <time.h>
namespace hal { namespace clock {
namespace { bool started = false, reported = false; }
void begin() { started = reported = false; }
void update() {
  if (!started && hal::wifi::connected()) {
    configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org");
    started = true;
  }
  char text[6];
  if (started && !reported && format(text)) {
    Serial.printf("Clock synced: %s UTC+8\n", text);
    reported = true;
  }
}
bool format(char *text) {
  time_t now = time(nullptr);
  if (now < 1704067200) { strlcpy(text, "--:--", 6); return false; }
  tm local;
  localtime_r(&now, &local);
  strftime(text, 6, "%H:%M", &local);
  return true;
}
}}
