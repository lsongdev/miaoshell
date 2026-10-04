#include "App.h"
#include "../hal/Magnetometer.h"
#include "../ui/Page.h"
#include <math.h>
namespace {
bool input(hal::Key key) {
  if (key == hal::Key::B) return false;
  if (key == hal::Key::A) {
    const auto value = hal::magnetometer::reading();
    if (!value.detected) hal::magnetometer::begin();
    else if (value.calibrating) hal::magnetometer::finishCalibration();
    else hal::magnetometer::startCalibration();
  }
  return true;
}
void leave() {
  hal::magnetometer::cancelCalibration();
}
void draw(Adafruit_GFX &g) {
  const auto value = hal::magnetometer::reading();
  if (!value.detected) {
    page::line(g, 1, "Sensor not detected");
    page::line(g, 3, "Requires a magnetometer");
    page::hint(g, "A:retry B:back");
    return;
  }
  page::line(g, 0, value.calibrating ? "Rotate in all directions" : "Keep board level");
  g.drawCircle(46, 53, 28, 1);
  g.setCursor(43, 17); g.print('N');
  g.setCursor(43, 84); g.print('S');
  g.setCursor(8, 50); g.print('W');
  g.setCursor(78, 50); g.print('E');
  if (value.valid) {
    const float radians = -value.heading * 3.14159265f / 180;
    const int x = 46 + sinf(radians) * 22, y = 53 - cosf(radians) * 22;
    g.drawLine(46, 53, x, y, 1); g.fillCircle(x, y, 3, 1);
  }
  g.setTextSize(2); g.setCursor(94, 36);
  g.print(value.valid ? String(static_cast<int>(value.heading)) : String("--"));
  g.setTextSize(1); g.setCursor(94, 56); g.print("deg");
  g.setCursor(94, 74); g.print(value.calibrating ? "Rotate..." : value.calibrated ? "Calibrated" : "Uncal.");
  page::hint(g, value.calibrating ? "A:finish B:back" : "A:calibrate B:back");
}
}
const App apps::compass = {"Compass", nullptr, leave, input, nullptr, nullptr, draw};
