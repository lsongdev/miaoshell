#pragma once
#include <stdint.h>
namespace hal { namespace imu {
struct Reading {
  bool detected = false, valid = false;
  float acceleration[3] = {}; // g
  float rotation[3] = {}; // degrees per second
};
bool begin();
void update(uint32_t now);
Reading reading();
bool zero(); // Capture rotation offsets while stationary.
}}
