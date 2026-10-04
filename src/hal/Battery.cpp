#include "Battery.h"
#include <BoardConfig.h>
namespace hal { namespace battery {
void begin() {
  if (board::batteryPin < 0) {
    Serial.println("Battery unavailable: no verified battery ADC configured");
    return;
  }
  analogSetPinAttenuation(board::batteryPin, ADC_11db);
}
int percent() {
  if (board::batteryPin < 0) return -1;
  const float volts = analogReadMilliVolts(board::batteryPin) * board::batteryDivider / 1000.0f;
  return constrain(static_cast<int>((volts - board::batteryEmpty) * 100 /
                                  (board::batteryFull - board::batteryEmpty)), 0, 100);
}
}}
