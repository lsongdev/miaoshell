/* Run the real shared bus and Core panel driver against a simulated LCD. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "boards/board.h"
#include "hal/display/lcd_panel.h"
#include "hal/spi_bus.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

static bool ips, probed, reset_output, ips_init, inversion;
static int levels[40], reset_pulses, bus_calls;
static uint8_t cmd, orientation, format;
static unsigned duty, updates, transfers;
static int left, right, top, bottom, cursor;
static uint16_t panel[PANEL_WIDTH * PANEL_HEIGHT];

esp_err_t gpio_config(const gpio_config_t *config) {
    if (config->pin_bit_mask == (1ULL << TFT_RESET)) {
        if (config->mode == GPIO_MODE_INPUT) {
            assert(!reset_output && config->pull_down_en == GPIO_PULLDOWN_ENABLE);
            probed = true;
        } else {
            assert(probed && config->pull_down_en == GPIO_PULLDOWN_DISABLE);
            reset_output = true;
        }
    }
    return ESP_OK;
}
int gpio_get_level(int pin) {
    assert(pin == TFT_RESET && probed && !reset_output);
    return ips;
}
esp_err_t gpio_set_level(int pin, int level) {
    if (pin == TFT_RESET) {
        assert(probed && reset_output);
        if (!level) reset_pulses++;
    }
    levels[pin] = level;
    return ESP_OK;
}
void vTaskDelay(unsigned ticks) { (void)ticks; }
esp_err_t spi_bus_initialize(int host, const spi_bus_config_t *config, int dma) {
    assert(host == SHARED_SPI_HOST && dma == SPI_DMA_CH_AUTO);
    assert(levels[TFT_CS] == 1 && levels[SD_CS] == 1);
    assert(config->mosi_io_num == 23 && config->miso_io_num == 19 && config->sclk_io_num == 18);
    assert(config->max_transfer_sz >= PANEL_WIDTH * DISPLAY_SCALE * 2);
    bus_calls++;
    return ESP_OK;
}
esp_err_t spi_bus_add_device(int host, const spi_device_interface_config_t *config,
                             spi_device_handle_t *device) {
    assert(host == SHARED_SPI_HOST && bus_calls == 1);
    assert(config->spics_io_num == 14 && config->mode == 0);
    assert(config->clock_speed_hz <= 40000000);
    *device = panel;
    return ESP_OK;
}
esp_err_t spi_device_polling_transmit(spi_device_handle_t device, spi_transaction_t *transaction) {
    assert(device == panel && transaction->length % 8 == 0);
    const uint8_t *data = transaction->tx_buffer;
    size_t length = transaction->length / 8;
    transfers++;
    if (!levels[TFT_DC]) {
        assert(length == 1 && reset_pulses == 1);
        cmd = data[0];
        if (cmd == 0x21) inversion = true;
        if (cmd == 0x20) inversion = false;
        if (cmd == 0x2c) cursor = 0;
    } else if (cmd == 0x2a || cmd == 0x2b) {
        assert(length == 4);
        int start = data[0] * 256 + data[1], end = data[2] * 256 + data[3];
        assert(start >= 0 && end >= start);
        if (cmd == 0x2a) { left = start; right = end; assert(right < PANEL_WIDTH); }
        else { top = start; bottom = end; assert(bottom < PANEL_HEIGHT); }
    } else if (cmd == 0x2c) {
        assert(length % 2 == 0);
        for (size_t i = 0; i < length; i += 2) {
            int x = left + cursor % (right - left + 1), y = top + cursor / (right - left + 1);
            assert(y <= bottom);
            panel[y * PANEL_WIDTH + x] = (uint16_t)(data[i] * 256 + data[i + 1]);
            cursor++;
        }
    } else if (cmd == 0x36) { assert(length == 1); orientation = data[0]; }
    else if (cmd == 0x3a) { assert(length == 1); format = data[0]; }
    else if (cmd == 0xc8) { assert(length == 3 && !memcmp(data, "\xff\x93\x42", 3)); ips_init = true; }
    return ESP_OK;
}
esp_err_t ledc_timer_config(const ledc_timer_config_t *config) {
    assert(config->timer_num == LEDC_TIMER_1 && config->speed_mode == LEDC_LOW_SPEED_MODE);
    assert(config->freq_hz > 0 && config->duty_resolution == LEDC_TIMER_10_BIT);
    return ESP_OK;
}
esp_err_t ledc_channel_config(const ledc_channel_config_t *config) {
    assert(config->gpio_num == 32 && config->channel == LEDC_CHANNEL_1 && config->timer_sel == LEDC_TIMER_1);
    duty = config->duty;
    return ESP_OK;
}
esp_err_t ledc_set_duty(int mode, int channel, uint32_t value) {
    assert(mode == LEDC_LOW_SPEED_MODE && channel == LEDC_CHANNEL_1);
    duty = value;
    return ESP_OK;
}
esp_err_t ledc_update_duty(int mode, int channel) {
    assert(mode == LEDC_LOW_SPEED_MODE && channel == LEDC_CHANNEL_1);
    updates++;
    return ESP_OK;
}

int main(int argc, char **argv) {
    assert(argc == 2 && (!strcmp(argv[1], "ips") || !strcmp(argv[1], "tn")));
    ips = !strcmp(argv[1], "ips");
    memset(panel, 0xff, sizeof(panel));
    /* Startup mounts SD before the LCD; initializing again must preserve its bus. */
    assert(shared_spi_init() == ESP_OK);
    assert(lcd_panel_init() == ESP_OK && bus_calls == 1);
    assert(ips_init == ips && inversion == ips);
    assert(orientation == 0x08 && format == 0x55 && duty == 1023);
    for (size_t i = 0; i < sizeof(panel) / sizeof(panel[0]); i++) assert(panel[i] == 0);

    uint16_t pixels[LCD_WIDTH * 3];
    for (unsigned i = 0; i < sizeof(pixels) / sizeof(pixels[0]); i++)
        pixels[i] = __builtin_bswap16((uint16_t)(0x1200 + i));
    lcd_panel_write_rows(7, 3, pixels);
    for (int y = 0; y < PANEL_HEIGHT; y++) for (int x = 0; x < PANEL_WIDTH; x++) {
        uint16_t expected = y >= 14 && y < 20 ? 0x1200 + (y / 2 - 7) * LCD_WIDTH + x / 2 : 0;
        assert(panel[y * PANEL_WIDTH + x] == expected);
    }
    lcd_panel_write_rows(LCD_HEIGHT - 1, 1, pixels);
    assert(top == PANEL_HEIGHT - 2 && bottom == PANEL_HEIGHT - 1);
    for (int y = top; y <= bottom; y++) for (int x = 0; x < PANEL_WIDTH; x++)
        assert(panel[y * PANEL_WIDTH + x] == 0x1200 + x / 2);
    unsigned before = transfers;
    lcd_panel_write_rows(0, 0, NULL);
    assert(transfers == before);
    lcd_panel_set_brightness(50); assert(duty == 511);
    lcd_panel_set_brightness(0); assert(duty == 10);
    lcd_panel_set_brightness(255); assert(duty == 1023 && updates == 3);
    puts("Core panel revision, shared SD bus, RGB565 scaling, partial rows and PWM passed");
}
