#pragma once
#include <Adafruit_GFX.h>
namespace icons {
inline void signal(Adafruit_GFX &g, int x, int y, int rssi) {
  const int bars = rssi > -55 ? 3 : rssi > -75 ? 2 : 1;
  for (int i = 0; i < 3; ++i) {
    const int h = 3 + i * 3;
    if (i < bars) g.fillRect(x + i * 4, y + 9 - h, 3, h, 1);
    else g.drawRect(x + i * 4, y + 9 - h, 3, h, 1);
  }
}
inline void lock(Adafruit_GFX &g, int x, int y) {
  g.drawRoundRect(x + 2, y, 5, 7, 2, 1);
  g.fillRoundRect(x, y + 4, 9, 7, 1, 1);
  g.drawPixel(x + 4, y + 7, 0);
  g.drawPixel(x + 4, y + 8, 0);
}
}
