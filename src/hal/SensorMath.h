#pragma once
#include <math.h>
#include <stdint.h>
namespace hal { namespace sensorMath {
inline int16_t signedWord(const uint8_t *data) {
  return static_cast<int16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
}
inline float thermistorC(float volts, float reference, float series, float r25,
                        float beta, bool toGround) {
  if (volts <= 0 || volts >= reference || series <= 0 || r25 <= 0 || beta <= 0) return NAN;
  const float resistance = series * (toGround ? volts / (reference - volts)
                                               : (reference - volts) / volts);
  return 1.0f / (1.0f / 298.15f + logf(resistance / r25) / beta) - 273.15f;
}
inline float heading(float x, float y) {
  if (!isfinite(x) || !isfinite(y) || (x == 0 && y == 0)) return NAN;
  float degrees = atan2f(y, x) * 180.0f / 3.14159265f;
  degrees = degrees < 0 ? degrees + 360.0f : degrees;
  return degrees >= 360.0f ? 0.0f : degrees;
}
}}
