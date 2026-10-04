#include "System.h"
namespace hal { namespace system {
Info info() { return {ESP.getChipModel(), ESP.getCpuFreqMHz(), ESP.getFreeHeap() / 1024,
                      ESP.getFlashChipSize() / 1024, millis() / 1000}; }
}}
