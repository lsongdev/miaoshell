#include "Thermistor.h"
#include "SensorMath.h"
#include <BoardConfig.h>
namespace hal { namespace thermistor {
void begin() { analogSetPinAttenuation(board::thermistor, ADC_11db); }
Reading read() {
  uint32_t raw = 0, millivolts = 0;
  for (int i = 0; i < 8; ++i) {
    raw += analogRead(board::thermistor);
    millivolts += analogReadMilliVolts(board::thermistor);
  }
  const float volts = millivolts / 8000.0f;
  const int adc = raw / 8;
  const float celsius = adc <= 8 || adc >= 4087 ? NAN :
    sensorMath::thermistorC(volts, board::adcReference, board::thermistorSeries,
                           board::thermistorR25, board::thermistorBeta, board::thermistorToGround);
  return {adc, volts, celsius};
}
}}
