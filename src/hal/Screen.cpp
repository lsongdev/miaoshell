#include "Screen.h"
#include <BoardConfig.h>
#include <SPI.h>
namespace hal { namespace screen {
namespace { Adafruit_ST7735 tft(board::tftCs, board::tftDc, board::tftReset); }
void begin() {
  // SD remains deselected; GPIO19 is used for TFT RESET, not SPI MISO.
  pinMode(board::sdCs, OUTPUT);
  digitalWrite(board::sdCs, HIGH);
  SPI.begin(board::spiClock, -1, board::spiMosi);
  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(20000000);
  tft.setRotation(board::displayRotation);
  tft.invertDisplay(false);
  tft.fillScreen(ST77XX_BLACK);
}
Adafruit_ST7735 &display() { return tft; }
}}
