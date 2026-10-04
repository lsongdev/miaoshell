#pragma once
#include <Adafruit_ST7735.h>
namespace hal { namespace screen {
void begin();
Adafruit_ST7735 &display();
}}
