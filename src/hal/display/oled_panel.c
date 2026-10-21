#include "boards/board.h"
#if defined(BOARD_MATRIXBIT)
#include "lcd_panel.h"
#include "driver/i2c.h"
#include <string.h>
static uint8_t frame[LCD_WIDTH * LCD_HEIGHT / 8];
static esp_err_t write_bytes(uint8_t control, const uint8_t *data, size_t size)
{
    i2c_cmd_handle_t cmd=i2c_cmd_link_create();
    if (!cmd) return ESP_ERR_NO_MEM;
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd,OLED_ADDRESS<<1,true);
    i2c_master_write_byte(cmd,control,true);
    i2c_master_write(cmd,data,size,true);
    i2c_master_stop(cmd);
    esp_err_t err=i2c_master_cmd_begin(I2C_NUM_0,cmd,pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return err;
}
esp_err_t lcd_panel_init(void)
{
    i2c_config_t cfg={.mode=I2C_MODE_MASTER,.sda_io_num=I2C_SDA,.scl_io_num=I2C_SCL,
        .sda_pullup_en=GPIO_PULLUP_ENABLE,.scl_pullup_en=GPIO_PULLUP_ENABLE,
        .master.clk_speed=400000};
    esp_err_t err=i2c_param_config(I2C_NUM_0,&cfg);
    if (err!=ESP_OK) return err;
    err=i2c_driver_install(I2C_NUM_0,I2C_MODE_MASTER,0,0,0);
    if (err!=ESP_OK) return err;
    const uint8_t init[]={0xae,0xd5,0x80,0xa8,0x3f,0xd3,0x00,0x40,0x8d,0x14,
        0x20,0x00,0xa1,0xc8,0xda,0x12,0x81,0xcf,0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0x2e,0xaf};
    err = write_bytes(0x00, init, sizeof(init));
    if (err != ESP_OK) i2c_driver_delete(I2C_NUM_0);
    return err;
}
void lcd_panel_set_brightness(uint8_t percent)
{
    if (percent > 100) percent = 100;
    const uint8_t contrast[] = {0x81, (uint8_t)(255u * percent / 100)};
    write_bytes(0x00, contrast, sizeof(contrast));
}
void lcd_panel_write_rows(int y, int rows, const uint16_t *pixels)
{
    if (rows<=0) return;
    for (int row=0;row<rows;row++) for (int x=0;x<LCD_WIDTH;x++) {
        uint16_t c=__builtin_bswap16(pixels[row*LCD_WIDTH+x]);
        unsigned brightness=((c>>11)&31)*2+((c>>5)&63)*3+(c&31);
        uint8_t *v=&frame[((y+row)/8)*LCD_WIDTH+x], mask=1u<<((y+row)%8);
        if (brightness>=130) *v|=mask; else *v&=(uint8_t)~mask;
    }
    int first=y/8,last=(y+rows-1)/8;
    const uint8_t window[]={0x21,0,LCD_WIDTH-1,0x22,first,last};
    ESP_ERROR_CHECK(write_bytes(0x00,window,sizeof(window)));
    ESP_ERROR_CHECK(write_bytes(0x40,frame+first*LCD_WIDTH,(last-first+1)*LCD_WIDTH));
}
#endif
