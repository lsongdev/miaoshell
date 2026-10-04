#pragma once
#include <Arduino.h>
namespace hal { namespace system {
struct Info { String chip; uint32_t cpuMHz, heapKB, flashKB, uptimeSeconds; };
Info info();
}}
