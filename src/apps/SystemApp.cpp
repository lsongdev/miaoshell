#include "App.h"
#include "../hal/System.h"
#include "../hal/Battery.h"
#include "../ui/Page.h"
namespace {
void draw(Adafruit_GFX &g) {
  const auto info = hal::system::info();
  page::line(g, 0, info.chip);
  page::line(g, 1, "CPU: " + String(info.cpuMHz) + " MHz");
  page::line(g, 2, "Heap: " + String(info.heapKB) + " KB");
  page::line(g, 3, "Flash: " + String(info.flashKB) + " KB");
  page::line(g, 4, "Uptime: " + String(info.uptimeSeconds) + " s");
  const int battery = hal::battery::percent();
  page::line(g, 5, battery < 0 ? "Battery: unavailable" : "Battery: " + String(battery) + "%");
  page::hint(g, "B: back");
}
}
const App apps::system = {"System", nullptr, nullptr, nullptr, nullptr, nullptr, draw};
