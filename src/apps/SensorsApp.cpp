#include "App.h"
#include "../hal/Light.h"
#include "../hal/Thermistor.h"
#include "../ui/Page.h"
namespace {
int light = 0, thermistor = 0;
uint32_t sampled = 0;
void update(uint32_t now) {
  if (now - sampled < 200) return;
  sampled = now;
  light = hal::light::raw();
  thermistor = hal::thermistor::raw();
}
void draw(Adafruit_GFX &g) {
  page::line(g, 0, "Light ADC: " + String(light));
  page::line(g, 2, "Thermistor: " + String(thermistor));
  page::line(g, 4, "Raw range: 0..4095");
  page::hint(g, "B: back");
}
}
const App apps::sensors = {"Sensors", nullptr, nullptr, nullptr, nullptr, update, draw};
