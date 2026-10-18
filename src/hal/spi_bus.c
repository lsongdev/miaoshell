#include "spi_bus.h"
#include "BoardConfig.h"
#include "driver/gpio.h"

esp_err_t shared_spi_init(void)
{
    static bool ready;
    if (ready) return ESP_OK;
    gpio_config_t cs = {
        .pin_bit_mask = (1ULL << TFT_CS) | (1ULL << SD_CS),
        .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t err = gpio_config(&cs);
    if (err != ESP_OK) return err;
    gpio_set_level(TFT_CS, 1);
    gpio_set_level(SD_CS, 1);
    spi_bus_config_t config = {
        .mosi_io_num = SPI_MOSI, .miso_io_num = SPI_MISO, .sclk_io_num = SPI_CLOCK,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * 2,
    };
    err = spi_bus_initialize(SHARED_SPI_HOST, &config, SPI_DMA_CH_AUTO);
    if (err == ESP_OK) ready = true;
    return err;
}
