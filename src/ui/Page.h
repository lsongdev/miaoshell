#pragma once
#include <Adafruit_GFX.h>
namespace page {
inline void line(Adafruit_GFX &g, int row, const String &text) {
  g.setCursor(6, 6 + row * 14);
  g.print(text);
}
inline void hint(Adafruit_GFX &g, const char *text) {
  g.setCursor(6, g.height() - 10);
  g.print(text);
}
}
