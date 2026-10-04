#pragma once
namespace hal { namespace battery {
void begin();
int percent(); // -1 means the board has no configured battery ADC.
}}
