#include "Light.h"
#include <BoardConfig.h>
namespace hal { namespace light {
void begin() { analogSetPinAttenuation(board::light, ADC_11db); }
Reading read() {
  uint32_t raw = 0, millivolts = 0;
  for (int i = 0; i < 8; ++i) {
    raw += analogRead(board::light);
    millivolts += analogReadMilliVolts(board::light);
  }
  const float volts = millivolts / 8000.0f;
  return {static_cast<int>(raw / 8), volts,
          constrain(static_cast<int>(volts * 100 / board::adcReference), 0, 100)};
}
}}
