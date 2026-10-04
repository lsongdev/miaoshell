#pragma once
#include <Adafruit_GFX.h>
namespace meter {
inline void value(Adafruit_GFX &g, const String &text, const char *unit) {
  const int size = text.length() <= 8 ? 3 : 2;
  g.setTextSize(size);
  g.setCursor((g.width() - text.length() * 6 * size) / 2, 28);
  g.print(text);
  g.setTextSize(1);
  g.setCursor((g.width() - strlen(unit) * 6) / 2, 59);
  g.print(unit);
}
}
