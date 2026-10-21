#include "boards/board.h"
#if !LCD_HEIGHT_COMPACT
#include "lcd_panel.h"
#include "pixel_scale.h"
#include "hal/spi_bus.h"
#include <stdbool.h>
#include <stddef.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SPI_HOST_ID SHARED_SPI_HOST
#ifdef BOARD_FOLOTOY
#define SPI_CLOCK_HZ 40000000
_Static_assert(LCD_WIDTH * DISPLAY_SCALE == PANEL_WIDTH, "Scaled width must fill the panel");
_Static_assert(LCD_HEIGHT * DISPLAY_SCALE == PANEL_HEIGHT, "Scaled height must fill the panel");
#else
#define SPI_CLOCK_HZ 20000000
#endif

enum {
    CMD_SWRESET = 0x01, CMD_SLPOUT = 0x11, CMD_NORON = 0x13, CMD_INVOFF = 0x20,
    CMD_DISPON = 0x29, CMD_CASET = 0x2a, CMD_RASET = 0x2b, CMD_RAMWR = 0x2c,
    CMD_MADCTL = 0x36, CMD_COLMOD = 0x3a,
    CMD_FRMCTR1 = 0xb1, CMD_FRMCTR2 = 0xb2, CMD_FRMCTR3 = 0xb3, CMD_INVCTR = 0xb4,
    CMD_PWCTR1 = 0xc0, CMD_PWCTR2 = 0xc1, CMD_PWCTR3 = 0xc2, CMD_PWCTR4 = 0xc3,
    CMD_PWCTR5 = 0xc4, CMD_VMCTR1 = 0xc5, CMD_GMCTRP1 = 0xe0, CMD_GMCTRN1 = 0xe1,
};

static const char *TAG = "lcd_panel";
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

#ifndef BOARD_FOLOTOY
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

#else
/* From tinymenu/examples/folotoy, adapted from FoloToy's MIT sources.
   See LICENSES/FoloToy-MIT.txt. Bytes are sent as big-endian RGB565. */
static void configure_panel(void)
{
    static const uint8_t commands[][16] = {
        {0xB0, 2, 0x00, 0xC0},
        {0xB2, 5, 0x05, 0x05, 0x00, 0x33, 0x33},
        {0xB7, 1, 0x35}, {0xBB, 1, 0x21}, {0xC0, 1, 0x2C},
        {0xC2, 1, 0x01}, {0xC3, 1, 0x0B}, {0xC4, 1, 0x20},
        {0xC6, 1, 0x0F}, {0xD0, 2, 0xA7, 0xA1}, {0xD0, 2, 0xA4, 0xA1},
        {0xD6, 1, 0xA1},
        {0xE0, 14, 0xD0, 0x04, 0x08, 0x0A, 0x09, 0x05, 0x2D,
                   0x43, 0x49, 0x09, 0x16, 0x15, 0x26, 0x2B},
        {0xE1, 14, 0xD0, 0x03, 0x09, 0x0A, 0x0A, 0x06, 0x2E,
                   0x44, 0x40, 0x3A, 0x15, 0x15, 0x26, 0x2A},
    };
    command(CMD_SWRESET, NULL, 0); wait_ms(150);
    command(CMD_SLPOUT, NULL, 0); wait_ms(120);
    for (unsigned i = 0; i < sizeof(commands) / sizeof(commands[0]); i++)
        command(commands[i][0], commands[i] + 2, commands[i][1]);
    wait_ms(10);
    const uint8_t format = 0x55, orientation = 0x00;
    command(CMD_COLMOD, &format, 1);
    command(CMD_MADCTL, &orientation, 1); /* native portrait, RGB */
    command(0x21, NULL, 0); /* inversion on */
    command(0x38, NULL, 0); /* idle mode off */
    command(CMD_DISPON, NULL, 0); wait_ms(100);
}
#endif

static void set_window(int x, int y, int width, int height)
{
    int right = x + width - 1, bottom = y + height - 1;
    const uint8_t columns[] = {x >> 8, x, right >> 8, right};
    const uint8_t lines[] = {y >> 8, y, bottom >> 8, bottom};
    command(CMD_CASET, columns, sizeof(columns));
    command(CMD_RASET, lines, sizeof(lines));
    command(CMD_RAMWR, NULL, 0);
}

esp_err_t lcd_panel_init(void)
{
    ESP_RETURN_ON_ERROR(shared_spi_init(), TAG, "spi bus");
    gpio_config_t pins = {
        .pin_bit_mask = (1ULL << TFT_DC),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&pins), TAG, "gpio");
    spi_device_interface_config_t device = {
        .clock_speed_hz = SPI_CLOCK_HZ, .mode = 0, .spics_io_num = TFT_CS, .queue_size = 1,
    };
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI_HOST_ID, &device, &spi), TAG, "spi device");

    configure_panel();
#ifdef BOARD_FOLOTOY
    /* Clear the full panel including the margins outside the viewport. */
    static uint16_t black[PANEL_WIDTH];
    set_window(0, 0, PANEL_WIDTH, PANEL_HEIGHT);
    for (int y = 0; y < PANEL_HEIGHT; y++) send(true, black, sizeof(black));
    /* 5 kHz, 10-bit PWM, as FoloToy's BSP; timer 0 stays free for a buzzer. */
    ledc_timer_config_t timer = {.speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_1, .freq_hz = 5000, .clk_cfg = LEDC_AUTO_CLK};
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "backlight timer");
    ledc_channel_config_t channel = {.gpio_num = TFT_BACKLIGHT, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_1, .timer_sel = LEDC_TIMER_1, .duty = 1023};
    ESP_RETURN_ON_ERROR(ledc_channel_config(&channel), TAG, "backlight");
#endif
    return ESP_OK;
}

void lcd_panel_set_brightness(uint8_t percent)
{
#ifdef BOARD_FOLOTOY
    if (percent < 1) percent = 1;
    if (percent > 100) percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 1023u * percent / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
#else
    (void)percent;
#endif
}

void lcd_panel_write_rows(int y, int rows, const uint16_t *pixels)
{
    if (rows <= 0) return;
#ifdef BOARD_FOLOTOY
    /* Exact 2x2 blocks, matching the integer expansion in tinymenu's demo.
       Partial refreshes address whole source rows without fractional edges. */
    static uint16_t strip[PANEL_WIDTH * DISPLAY_SCALE];
    set_window(0, y * DISPLAY_SCALE, PANEL_WIDTH, rows * DISPLAY_SCALE);
    for (int source = 0; source < rows; source++) {
        pixel_scale_rgb565(pixels + source * LCD_WIDTH, LCD_WIDTH, 1, DISPLAY_SCALE, strip);
        send(true, strip, sizeof(strip));
    }
#else
    set_window(0, y, LCD_WIDTH, rows);
    send(true, pixels, (size_t)rows * LCD_WIDTH * 2);
#endif
}

#endif
