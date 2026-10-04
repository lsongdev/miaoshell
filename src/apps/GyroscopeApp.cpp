#include "App.h"
#include "../hal/Imu.h"
#include "../ui/Page.h"
namespace {
uint32_t zeroedUntil = 0;
bool input(hal::Key key) {
  if (key == hal::Key::B) return false;
  if (key == hal::Key::A) {
    const auto value = hal::imu::reading();
    if (!value.detected) hal::imu::begin();
    else if (hal::imu::zero()) zeroedUntil = millis() + 1500;
  }
  return true;
}
void draw(Adafruit_GFX &g) {
  const auto value = hal::imu::reading();
  if (!value.detected) {
    page::line(g, 1, "Sensor not detected");
    page::line(g, 3, "Gyroscope unavailable");
    page::hint(g, "A:retry B:back");
    return;
  }
  page::line(g, 0, !value.valid ? "Waiting for sensor" :
             static_cast<int32_t>(zeroedUntil - millis()) > 0 ? "Zeroed at rest" : "Rotation / deg per sec");
  const char *axes[] = {"X", "Y", "Z"};
  for (int axis = 0; axis < 3; ++axis) {
    const int y = 25 + axis * 23;
    g.setCursor(6, y); g.print(axes[axis]);
    g.setCursor(27, y); g.print(value.valid ? String(value.rotation[axis], 1) : String("--"));
    g.drawFastHLine(84, y + 3, 66, 1); g.drawFastVLine(117, y, 7, 1);
    if (value.valid) {
      const int extent = constrain(static_cast<int>(value.rotation[axis] * 32 / 250), -32, 32);
      g.fillRect(extent < 0 ? 117 + extent : 117, y + 1, abs(extent), 5, 1);
    }
  }
  page::hint(g, "A:zero at rest B:back");
}
}
const App apps::gyroscope = {"Gyroscope", nullptr, nullptr, input, nullptr, nullptr, draw};
