#pragma once
#include "Key.h"
namespace hal { namespace buttons {
void begin();
Key poll(uint32_t now);
bool pressed(Key key);
int pin(Key key);
}}
