/*
 * Arduino entry point.
 *
 * The Arduino core starts FreeRTOS, initialises NVS and then runs setup()
 * once and loop() forever on its loop task. The firmware itself is plain C
 * behind firmware.h; this file only bridges the two.
 */
#include <Arduino.h>

#include "firmware.h"

namespace {
constexpr unsigned long kSerialBaud = 115200;
// Yields to lower-priority tasks (idle/watchdog) and sets the button poll rate.
constexpr uint32_t kLoopIntervalMs = 5;
}  // namespace

void setup() {
    Serial.begin(kSerialBaud);
    firmware_init();
}

void loop() {
    firmware_loop();
    delay(kLoopIntervalMs);
}
