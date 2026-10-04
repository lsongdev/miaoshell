#pragma once
#include <stddef.h>
#include <stdint.h>
namespace hal { namespace i2c {
bool begin();
bool read(uint8_t address, uint8_t reg, uint8_t *data, size_t length);
bool write(uint8_t address, uint8_t reg, uint8_t value);
#ifdef XIAOMIAO_I2C_DIAGNOSTICS
void diagnose(); // Read-only address probes; restores configured pin order.
#endif
}}
