#include "Thermistor.h"
#include <BoardConfig.h>
namespace hal { namespace thermistor {
void begin() { analogSetPinAttenuation(board::thermistor, ADC_11db); }
int raw() { return analogRead(board::thermistor); }
}}
