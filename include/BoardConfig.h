#pragma once
/* Board wiring, display geometry and available shell peripherals. */
#ifdef BOARD_FOLOTOY
#define TFT_CS 1
#define TFT_DC 20
#define TFT_RESET -1
#define TFT_BACKLIGHT 21
#define SPI_CLOCK 8
#define SPI_MOSI 9
#define SPI_MISO -1
#define LCD_WIDTH 160
#define LCD_HEIGHT 128
#define STATUS_HEIGHT 16
#define PANEL_WIDTH 240
#define PANEL_HEIGHT 320
#define DISPLAY_DESCRIPTION "ST7789P3 240x320"
#define CHIP_DESCRIPTION "ESP32-C3"
#define BUTTON_ADC_CHANNEL ADC_CHANNEL_0
#define BOARD_HAS_SDCARD 0
#define BOARD_HAS_SENSORS 0
#define BOARD_HAS_BUZZER 0
/* No optional motion header is wired on this target. */
#define I2C_SDA -1
#define I2C_SCL -1
#elif defined(BOARD_MATRIXBIT) || defined(BOARD_M5STICKC) || defined(BOARD_SSD1306)
#define LCD_HEIGHT_COMPACT 1
#define STATUS_HEIGHT 12
#define BOARD_HAS_SDCARD 0
#define BOARD_HAS_SENSORS 0
#define BOARD_HAS_BUZZER 0
#define CHIP_DESCRIPTION "ESP32"
#ifdef BOARD_M5STICKC
#define LCD_WIDTH 160
#define LCD_HEIGHT 80
#define DISPLAY_DESCRIPTION "ST7735S 160x80"
#define BUTTON_NAV_PIN 39
#define BUTTON_OK_PIN 37
#define I2C_SDA 21
#define I2C_SCL 22
#else
#define LCD_WIDTH 128
#define LCD_HEIGHT 64
#define DISPLAY_DESCRIPTION "SSD1306 128x64"
#define OLED_ADDRESS 0x3c
#ifdef BOARD_MATRIXBIT
#define BUTTON_NAV_PIN 0
#define BUTTON_OK_PIN 2
#define I2C_SDA 23
#define I2C_SCL 22
#else
#define BUTTON_UP_PIN 25
#define BUTTON_DOWN_PIN 26
#define BUTTON_OK_PIN 27
#define I2C_SDA 21
#define I2C_SCL 22
#endif
#endif
#define PANEL_WIDTH LCD_WIDTH
#define PANEL_HEIGHT LCD_HEIGHT
#else
#define PANEL_WIDTH 160
#define PANEL_HEIGHT 128
#define DISPLAY_DESCRIPTION "ST7735 160x128"
#define CHIP_DESCRIPTION "ESP32"
#define BOARD_HAS_SDCARD 1
#define BOARD_HAS_SENSORS 1
#define BOARD_HAS_BUZZER 1

/* ST7735 and SD share SPI2. GPIO19 must remain MISO input; reset the LCD
   with SWRESET, never drive the pin labelled RES in older pin tables. */
#define TFT_CS 5
#define TFT_DC 4
#define TFT_RESET -1
#define SPI_CLOCK 18
#define SPI_MOSI 23
#define SPI_MISO 19
#define SD_CS 22
#define LCD_WIDTH 160
#define LCD_HEIGHT 128
#define STATUS_HEIGHT 16

/* Buttons are active low. GPIO34/35 are input-only and use external pull-ups. */
#define BUTTON_UP_PIN 2
#define BUTTON_DOWN_PIN 13
#define BUTTON_LEFT_PIN 27
#define BUTTON_RIGHT_PIN 35
#define BUTTON_A_PIN 34
#define BUTTON_B_PIN 12

#define BUZZER_PIN 14

/* I2C header, used only by the optional motion sensor drivers. */
#define I2C_SDA 21
#define I2C_SCL 15

/* Analog sensors on ADC1: light on GPIO36, NTC thermistor on GPIO39. */
#define LIGHT_CHANNEL ADC_CHANNEL_0
#define THERMISTOR_CHANNEL ADC_CHANNEL_3
#define ADC_REFERENCE 3.3f
#define THERMISTOR_SERIES 10000.0f
#define THERMISTOR_R25 10000.0f
#define THERMISTOR_BETA 3950.0f
#define THERMISTOR_TO_GROUND true

#endif

#ifndef LCD_HEIGHT_COMPACT
#define LCD_HEIGHT_COMPACT 0
#endif
#if defined(BOARD_MATRIXBIT) || defined(BOARD_M5STICKC)
#define BOARD_TWO_BUTTONS 1
#else
#define BOARD_TWO_BUTTONS 0
#endif
#if defined(BOARD_FOLOTOY) || defined(BOARD_SSD1306) || BOARD_TWO_BUTTONS
#define BOARD_LIMITED_INPUT 1
#else
#define BOARD_LIMITED_INPUT 0
#endif
