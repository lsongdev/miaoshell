#pragma once
namespace hal { namespace light {
struct Reading { int raw; float volts; int level; };
void begin();
Reading read();
}}
