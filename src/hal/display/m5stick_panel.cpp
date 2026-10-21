#include "boards/board.h"
#ifdef BOARD_M5STICKC
#include <M5StickC.h>
#include "lcd_panel.h"
extern "C" esp_err_t lcd_panel_init(void)
{
    M5.begin();
    M5.Lcd.setRotation(1);
    M5.Lcd.fillScreen(TFT_BLACK);
    return ESP_OK;
}
extern "C" void lcd_panel_write_rows(int y, int rows, const uint16_t *pixels)
{
    // The compositor already stores SPI byte order.
    M5.Lcd.setSwapBytes(false);
    M5.Lcd.pushImage(0,y,LCD_WIDTH,rows,pixels);
}
extern "C" void lcd_panel_set_brightness(uint8_t percent)
{
    // LDO2, 2.5-3.2 V: about eight visible steps.
    M5.Axp.ScreenBreath(percent > 100 ? 100 : percent);
}
extern "C" int board_power_key(void)
{
    return M5.Axp.GetBtnPress()==0x02 ? 'b' : -1;
}
#endif
