#pragma once
#include <stdint.h>
namespace hal { namespace magnetometer {
struct Reading {
  bool detected = false, valid = false, calibrated = false, calibrating = false;
  float heading = 0;
  float field[3] = {}; // microtesla, board axes; hold level for heading.
};
bool begin();
void update(uint32_t now);
Reading reading();
void startCalibration();
bool finishCalibration();
void cancelCalibration();
}}
