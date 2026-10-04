#include "Magnetometer.h"
#include "I2c.h"
#include "SensorMath.h"
#include <Arduino.h>
#include <float.h>
namespace hal { namespace magnetometer {
namespace {
constexpr uint8_t address = 0x1E;
Reading current;
uint32_t sampled = 0;
float offsets[3] = {}, low[3] = {}, high[3] = {};
float raw[3] = {};
uint32_t samples = 0;
}
bool begin() {
  current = {}; memset(offsets, 0, sizeof(offsets));
  uint8_t id[3];
  if (!i2c::begin() || !i2c::read(address, 0x0A, id, 3) || memcmp(id, "H43", 3)) {
    Serial.println("HMC5883L compass not detected"); return false;
  }
  // 8-sample averaging, 15 Hz, +/-1.3 gauss, continuous conversion.
  current.detected = i2c::write(address, 0x00, 0x70) && i2c::write(address, 0x01, 0x20) &&
                     i2c::write(address, 0x02, 0x00);
  sampled = millis();
  Serial.printf("HMC5883L compass: %s\n", current.detected ? "ready" : "setup failed");
  return current.detected;
}
void update(uint32_t now) {
  if (!current.detected || now - sampled < 100) return;
  sampled = now;
  uint8_t status, data[6];
  if (!i2c::read(address, 0x09, &status, 1)) { current.valid = false; return; }
  if (!(status & 1)) return;
  current.valid = i2c::read(address, 0x03, data, sizeof(data));
  if (!current.valid) return;
  const int16_t values[] = {sensorMath::signedWord(data), sensorMath::signedWord(data + 4),
                            sensorMath::signedWord(data + 2)}; // Sensor outputs X,Z,Y.
  for (int axis = 0; axis < 3; ++axis)
    if (values[axis] == -4096) { current.valid = false; return; }
  for (int axis = 0; axis < 3; ++axis) {
    raw[axis] = values[axis] * 100.0f / (axis == 2 ? 980.0f : 1100.0f);
    if (current.calibrating) {
      low[axis] = fminf(low[axis], raw[axis]); high[axis] = fmaxf(high[axis], raw[axis]);
    }
    current.field[axis] = raw[axis] - offsets[axis];
  }
  if (current.calibrating) ++samples;
  current.heading = sensorMath::heading(current.field[0], current.field[1]);
  current.valid = isfinite(current.heading);
}
Reading reading() { return current; }
void startCalibration() {
  if (!current.detected) return;
  for (int axis = 0; axis < 3; ++axis) { low[axis] = FLT_MAX; high[axis] = -FLT_MAX; }
  samples = 0; current.calibrating = true;
}
bool finishCalibration() {
  if (!current.calibrating) return false;
  if (samples < 20 || high[0] - low[0] < 10 || high[1] - low[1] < 10) return false;
  for (int axis = 0; axis < 3; ++axis) offsets[axis] = (low[axis] + high[axis]) / 2;
  current.calibrating = false; current.calibrated = true; current.valid = false;
  return true;
}
void cancelCalibration() { current.calibrating = false; }
}}
