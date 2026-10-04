#pragma once
#include <Arduino.h>

// ESP32 XiaoMiao handheld reference pinout. Confirm against your revision.
namespace board {
constexpr int tftCs = 5, tftDc = 4, tftReset = 19;
constexpr int spiClock = 18, spiMosi = 23, sdCs = 22;
constexpr int buttons[] = {2, 13, 27, 35, 34, 12}; // Up Down Left Right A B
constexpr int light = 36, thermistor = 39, buzzer = 14;
constexpr int i2cSda = 21, i2cScl = 15;
// Reference NTC circuit assumptions; calibrate against this board revision.
constexpr float adcReference = 3.3f, thermistorSeries = 10000.0f;
constexpr float thermistorR25 = 10000.0f, thermistorBeta = 3950.0f;
constexpr bool thermistorToGround = true;
constexpr int width = 160, height = 128, statusHeight = 16;
constexpr uint8_t displayRotation = 3;
// No verified battery ADC in the reference. Enable only with measured wiring.
constexpr int batteryPin = -1;
constexpr float batteryDivider = 2.0f;
constexpr float batteryEmpty = 3.3f, batteryFull = 4.2f;
}
