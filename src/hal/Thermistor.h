#pragma once
namespace hal { namespace thermistor {
struct Reading { int raw; float volts; float celsius; };
void begin();
Reading read();
}}
