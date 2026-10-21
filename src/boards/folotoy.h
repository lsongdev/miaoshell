#pragma once
#define BOARD_NAME "FoloToy"
#define BOARD_BUTTON_COUNT 3
#define DISPLAY_DESCRIPTION "ST7789P3 240x320"
#define CHIP_DESCRIPTION "ESP32-C3"
/* Integer pixel doubling, matching tinymenu's crisp demo rendering. */
#define LCD_WIDTH 120
#define LCD_HEIGHT 160
#define DISPLAY_SCALE 2
#define PANEL_WIDTH 240
#define PANEL_HEIGHT 320
#define DISPLAY_SAFE_INSET 8
#define BOARD_HAS_SDCARD 0
#define BOARD_HAS_SENSORS 0
#define BOARD_HAS_BUZZER 0
/* Backlight PWM on GPIO21. */
#define BOARD_HAS_BRIGHTNESS 1
#define TFT_CS 1
#define TFT_DC 20
#define TFT_RESET -1
#define TFT_BACKLIGHT 21
#define SPI_CLOCK 8
#define SPI_MOSI 9
#define SPI_MISO -1
#define BUTTON_ADC_CHANNEL ADC_CHANNEL_0
/* No optional motion header is wired on this target. */
#define I2C_SDA -1
#define I2C_SCL -1
