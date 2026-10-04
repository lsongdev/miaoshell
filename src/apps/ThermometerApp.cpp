#include "App.h"
#include "../hal/Thermistor.h"
#include "../ui/Meter.h"
#include "../ui/Page.h"
#include <math.h>
namespace {
hal::thermistor::Reading value = {};
uint32_t sampled = 0;
void enter() { value = hal::thermistor::read(); sampled = millis(); }
void update(uint32_t now) {
  if (now - sampled < 250) return;
  sampled = now; value = hal::thermistor::read();
}
void draw(Adafruit_GFX &g) {
  page::line(g, 0, "NTC temperature");
  const bool valid = isfinite(value.celsius) && value.celsius >= -40 && value.celsius <= 125;
  meter::value(g, valid ? String(value.celsius, 1) : String("--"), "C (estimate)");
  page::line(g, 5, "ADC " + String(value.raw) + "  " + String(value.volts, 2) + "V");
  page::line(g, 6, valid ? "Uncalibrated" : "Check sensor circuit");
  page::hint(g, "B:back");
}
}
const App apps::thermometer = {"Thermometer", enter, nullptr, nullptr, nullptr, update, draw};
