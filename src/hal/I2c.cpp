#include "I2c.h"
#include <Wire.h>
#include <BoardConfig.h>
namespace hal { namespace i2c {
namespace { bool ready = false; }
bool begin() {
  if (!ready) {
    ready = Wire.begin(board::i2cSda, board::i2cScl, 100000);
    Wire.setTimeOut(10);
  }
  return ready;
}
bool read(uint8_t address, uint8_t reg, uint8_t *data, size_t length) {
  if (!ready) return false;
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, length, true) != length) return false;
  for (size_t i = 0; i < length; ++i) data[i] = Wire.read();
  return true;
}
bool write(uint8_t address, uint8_t reg, uint8_t value) {
  if (!ready) return false;
  Wire.beginTransmission(address);
  Wire.write(reg); Wire.write(value);
  return Wire.endTransmission() == 0;
}
#ifdef XIAOMIAO_I2C_DIAGNOSTICS
void diagnose() {
  for (int order = 0; order < 2; ++order) {
    Wire.end();
    const int sda = order ? board::i2cScl : board::i2cSda;
    const int scl = order ? board::i2cSda : board::i2cScl;
    Wire.begin(sda, scl, 100000); Wire.setTimeOut(10);
    Serial.printf("I2C probe SDA=%d SCL=%d:", sda, scl);
    int count = 0;
    for (uint8_t address = 0x08; address < 0x78; ++address) {
      Wire.beginTransmission(address);
      if (Wire.endTransmission() == 0) { Serial.printf(" 0x%02x", address); ++count; }
    }
    if (!count) Serial.print(" no responders");
    Serial.println();
  }
  Wire.end(); ready = false; begin();
}
#endif
}}
