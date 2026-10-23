#pragma once
#define BOARD_NAME "M5Stack Core"
#define BOARD_BUTTON_COUNT 3
#define DISPLAY_DESCRIPTION "ILI9341/9342C 320x240"
#define CHIP_DESCRIPTION "ESP32"
/* Exact 2x pixels keep the full-screen framebuffer at 37.5 KiB. */
#define LCD_WIDTH 160
#define LCD_HEIGHT 120
#define DISPLAY_SCALE 2
#define PANEL_WIDTH 320
#define PANEL_HEIGHT 240
#define BOARD_HAS_SDCARD 1
#define BOARD_HAS_SENSORS 0
#define BOARD_HAS_BUZZER 1
#define BOARD_HAS_BRIGHTNESS 1

/* LCD and TF slot share SPI2; neither is initialized through Arduino SPI. */
#define TFT_CS 14
#define TFT_DC 27
#define TFT_RESET 33
#define TFT_BACKLIGHT 32
#define SPI_CLOCK 18
#define SPI_MOSI 23
#define SPI_MISO 19
#define SD_CS 4

/* Active low, with external pull-ups: left A, center B, right C. */
#define BUTTON_UP_PIN 39
#define BUTTON_OK_PIN 38
#define BUTTON_DOWN_PIN 37
#define BUZZER_PIN 25
#define I2C_SDA 21
#define I2C_SCL 22
