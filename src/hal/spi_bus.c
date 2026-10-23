#include "spi_bus.h"
#include "boards/board.h"
#include "driver/gpio.h"
#include <stdbool.h>

esp_err_t shared_spi_init(void)
{
#if LCD_HEIGHT_COMPACT
    return ESP_OK;
#else
    static bool ready;
    if (ready) return ESP_OK;
#ifdef BOARD_FOLOTOY
    /* Release holds left by the stock deep-sleep firmware before using SPI. */
    gpio_deep_sleep_hold_dis();
    const int pins[] = {TFT_CS, TFT_DC, SPI_CLOCK, SPI_MOSI, TFT_BACKLIGHT};
    for (unsigned i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
        gpio_set_direction(pins[i], GPIO_MODE_OUTPUT);
        gpio_set_level(pins[i], pins[i] == TFT_CS);
        gpio_hold_dis(pins[i]);
    }
#endif
    gpio_config_t cs = {
        .pin_bit_mask = (1ULL << TFT_CS)
#if BOARD_HAS_SDCARD
            | (1ULL << SD_CS)
#endif
        ,
        .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t err = gpio_config(&cs);
    if (err != ESP_OK) return err;
    gpio_set_level(TFT_CS, 1);
#if BOARD_HAS_SDCARD
    gpio_set_level(SD_CS, 1);
#endif
    spi_bus_config_t config = {
        .mosi_io_num = SPI_MOSI, .miso_io_num = SPI_MISO, .sclk_io_num = SPI_CLOCK,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * 2,
    };
    err = spi_bus_initialize(SHARED_SPI_HOST, &config, SPI_DMA_CH_AUTO);
    if (err == ESP_OK) ready = true;
    return err;
#endif
}
