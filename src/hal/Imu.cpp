#include "Imu.h"
#include "I2c.h"
#include "SensorMath.h"
#include <Arduino.h>
namespace hal { namespace imu {
namespace {
Reading current;
uint8_t address = 0;
uint32_t sampled = 0;
float rawRotation[3] = {}, bias[3] = {};
}
bool begin() {
  current = {}; address = 0;
  memset(bias, 0, sizeof(bias));
  if (!i2c::begin()) return false;
  for (uint8_t candidate : {uint8_t(0x68), uint8_t(0x69)}) {
    uint8_t id;
    if (i2c::read(candidate, 0x75, &id, 1) && id == 0x68) { address = candidate; break; }
  }
  if (!address) { Serial.println("MPU6050 not detected"); return false; }
  // Wake using the gyro PLL; +/-2 g, +/-250 deg/s, 21 Hz low-pass, 50 Hz sample rate.
  current.detected = i2c::write(address, 0x6B, 0x01) && i2c::write(address, 0x6C, 0x00) &&
                     i2c::write(address, 0x1A, 0x04) && i2c::write(address, 0x19, 19) &&
                     i2c::write(address, 0x1B, 0x00) && i2c::write(address, 0x1C, 0x00);
  sampled = millis(); // Allow the sensor to settle without blocking input.
  Serial.printf("MPU6050: %s at 0x%02x\n", current.detected ? "ready" : "setup failed", address);
  return current.detected;
}
void update(uint32_t now) {
  if (!current.detected || now - sampled < 50) return;
  sampled = now;
  uint8_t data[14];
  current.valid = i2c::read(address, 0x3B, data, sizeof(data));
  if (!current.valid) return;
  for (int axis = 0; axis < 3; ++axis) {
    current.acceleration[axis] = sensorMath::signedWord(data + axis * 2) / 16384.0f;
    rawRotation[axis] = sensorMath::signedWord(data + 8 + axis * 2) / 131.0f;
    current.rotation[axis] = rawRotation[axis] - bias[axis];
  }
}
Reading reading() { return current; }
bool zero() {
  if (!current.valid) return false;
  for (int axis = 0; axis < 3; ++axis) { bias[axis] = rawRotation[axis]; current.rotation[axis] = 0; }
  return true;
}
}}
