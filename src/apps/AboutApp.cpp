#include "App.h"
#include "../ui/Page.h"

namespace {
void draw(Adafruit_GFX &g) {
  page::line(g, 0, "XiaoMiao Shell");
  page::line(g, 2, "PlatformIO firmware");
  page::line(g, 4, "Wi-Fi and MQTT apps");
  page::line(g, 5, "Light and temperature");
  page::hint(g, "B:back");
}
}

const App apps::about = {"About", nullptr, nullptr, nullptr, nullptr, nullptr, draw};
