#include "App.h"
#include "../hal/Light.h"
#include "../ui/Meter.h"
#include "../ui/Page.h"
namespace {
hal::light::Reading value = {};
uint32_t sampled = 0;
void enter() { value = hal::light::read(); sampled = millis(); }
void update(uint32_t now) {
  if (now - sampled < 200) return;
  sampled = now; value = hal::light::read();
}
void draw(Adafruit_GFX &g) {
  page::line(g, 0, "Relative brightness");
  meter::value(g, String(value.level) + "%", "Light level");
  g.drawRoundRect(10, 73, 140, 7, 2, 1);
  if (value.level) g.fillRect(12, 75, value.level * 136 / 100, 3, 1);
  page::line(g, 6, "ADC " + String(value.raw) + "  " + String(value.volts, 2) + "V");
  page::hint(g, "B:back");
}
}
const App apps::light = {"Light", enter, nullptr, nullptr, nullptr, update, draw};
