#include "App.h"
#include "../hal/Buttons.h"
#include "../ui/Page.h"
namespace {
void draw(Adafruit_GFX &g) {
  const char *names[] = {"Up", "Down", "Left", "Right", "A", "B"};
  for (int i = 0; i < 6; ++i) {
    page::line(g, i, String(names[i]) + " GPIO" + String(hal::buttons::pin(static_cast<hal::Key>(i))) +
               (hal::buttons::pressed(static_cast<hal::Key>(i)) ? ": pressed" : ": released"));
  }
  page::hint(g, "B: back");
}
}
const App apps::buttons = {"Buttons", nullptr, nullptr, nullptr, nullptr, nullptr, draw};
