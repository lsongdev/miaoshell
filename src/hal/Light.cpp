#include "Light.h"
#include <BoardConfig.h>
namespace hal { namespace light {
void begin() { analogSetPinAttenuation(board::light, ADC_11db); }
int raw() { return analogRead(board::light); }
}}
