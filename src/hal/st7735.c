#include "st7735.h"
#include <stdbool.h>
#include <stddef.h>
#include "BoardConfig.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SPI_HOST_ID SPI2_HOST
#define SPI_CLOCK_HZ 20000000

enum {
    CMD_SWRESET = 0x01, CMD_SLPOUT = 0x11, CMD_NORON = 0x13, CMD_INVOFF = 0x20,
    CMD_DISPON = 0x29, CMD_CASET = 0x2a, CMD_RASET = 0x2b, CMD_RAMWR = 0x2c,
    CMD_MADCTL = 0x36, CMD_COLMOD = 0x3a,
    CMD_FRMCTR1 = 0xb1, CMD_FRMCTR2 = 0xb2, CMD_FRMCTR3 = 0xb3, CMD_INVCTR = 0xb4,
    CMD_PWCTR1 = 0xc0, CMD_PWCTR2 = 0xc1, CMD_PWCTR3 = 0xc2, CMD_PWCTR4 = 0xc3,
    CMD_PWCTR5 = 0xc4, CMD_VMCTR1 = 0xc5, CMD_GMCTRP1 = 0xe0, CMD_GMCTRN1 = 0xe1,
};

static const char *TAG = "st7735";
static spi_device_handle_t spi;

static void send(bool data, const void *bytes, size_t length)
{
    gpio_set_level(TFT_DC, data);
    spi_transaction_t t = {.length = length * 8, .tx_buffer = bytes};
    ESP_ERROR_CHECK(spi_device_polling_transmit(spi, &t));
}

static void command(uint8_t cmd, const uint8_t *bytes, size_t length)
{
    send(false, &cmd, 1);
    if (length) send(true, bytes, length);
}

static void wait_ms(int ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

/* Init sequence for black-tab modules, as used by Adafruit_ST7735 (INITR_BLACKTAB). */
static void configure_panel(void)
{
    static const uint8_t frame_rate[] = {0x01, 0x2c, 0x2d};
    static const uint8_t frame_rate_partial[] = {0x01, 0x2c, 0x2d, 0x01, 0x2c, 0x2d};
    static const uint8_t inversion[] = {0x07};
    static const uint8_t power1[] = {0xa2, 0x02, 0x84}, power2[] = {0xc5},
        power3[] = {0x0a, 0x00}, power4[] = {0x8a, 0x2a}, power5[] = {0x8a, 0xee},
        vcom[] = {0x0e};
    static const uint8_t pixel_format[] = {0x05};   /* 16 bit/pixel */
    static const uint8_t orientation[] = {0x60};    /* MX | MV, RGB order: rotation 3 */
    static const uint8_t gamma_pos[] = {0x02, 0x1c, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2d,
                                        0x29, 0x25, 0x2b, 0x39, 0x00, 0x01, 0x03, 0x10};
    static const uint8_t gamma_neg[] = {0x03, 0x1d, 0x07, 0x06, 0x2e, 0x2c, 0x29, 0x2d,
                                        0x2e, 0x2e, 0x37, 0x3f, 0x00, 0x00, 0x02, 0x10};

    command(CMD_SWRESET, NULL, 0); wait_ms(150);
    command(CMD_SLPOUT, NULL, 0); wait_ms(500);
    command(CMD_FRMCTR1, frame_rate, sizeof(frame_rate));
    command(CMD_FRMCTR2, frame_rate, sizeof(frame_rate));
    command(CMD_FRMCTR3, frame_rate_partial, sizeof(frame_rate_partial));
    command(CMD_INVCTR, inversion, sizeof(inversion));
    command(CMD_PWCTR1, power1, sizeof(power1));
    command(CMD_PWCTR2, power2, sizeof(power2));
    command(CMD_PWCTR3, power3, sizeof(power3));
    command(CMD_PWCTR4, power4, sizeof(power4));
    command(CMD_PWCTR5, power5, sizeof(power5));
    command(CMD_VMCTR1, vcom, sizeof(vcom));
    command(CMD_COLMOD, pixel_format, sizeof(pixel_format));
    command(CMD_MADCTL, orientation, sizeof(orientation));
    command(CMD_INVOFF, NULL, 0);
    command(CMD_GMCTRP1, gamma_pos, sizeof(gamma_pos));
    command(CMD_GMCTRN1, gamma_neg, sizeof(gamma_neg));
    command(CMD_NORON, NULL, 0); wait_ms(10);
    command(CMD_DISPON, NULL, 0); wait_ms(100);
}

esp_err_t st7735_init(void)
{
    /* The SD card shares the bus; keep it deselected. */
    gpio_config_t pins = {
        .pin_bit_mask = (1ULL << TFT_DC) | (1ULL << TFT_RESET) | (1ULL << SD_CS),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&pins), TAG, "gpio");
    gpio_set_level(SD_CS, 1);

    spi_bus_config_t bus = {
        .mosi_io_num = SPI_MOSI, .miso_io_num = -1, .sclk_io_num = SPI_CLOCK,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * 2,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI_HOST_ID, &bus, SPI_DMA_CH_AUTO), TAG, "spi bus");
    spi_device_interface_config_t device = {
        .clock_speed_hz = SPI_CLOCK_HZ, .mode = 0, .spics_io_num = TFT_CS, .queue_size = 1,
    };
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI_HOST_ID, &device, &spi), TAG, "spi device");

    gpio_set_level(TFT_RESET, 1); wait_ms(20);
    gpio_set_level(TFT_RESET, 0); wait_ms(20);
    gpio_set_level(TFT_RESET, 1); wait_ms(120);
    configure_panel();
    return ESP_OK;
}

void st7735_write_rows(int y, int rows, const uint16_t *pixels)
{
    if (rows <= 0) return;
    const uint8_t columns[] = {0, 0, 0, LCD_WIDTH - 1};
    const uint8_t lines[] = {0, (uint8_t)y, 0, (uint8_t)(y + rows - 1)};
    command(CMD_CASET, columns, sizeof(columns));
    command(CMD_RASET, lines, sizeof(lines));
    command(CMD_RAMWR, NULL, 0);
    send(true, pixels, (size_t)rows * LCD_WIDTH * 2);
}
