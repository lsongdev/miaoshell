#pragma once
#define BOARD_NAME "XiaoMiao"
#define BOARD_BUTTON_COUNT 6
#define DISPLAY_DESCRIPTION "ST7735 160x128"
#define CHIP_DESCRIPTION "ESP32"
#define LCD_WIDTH 160
#define LCD_HEIGHT 128
#define BOARD_HAS_SDCARD 1
#define BOARD_HAS_SENSORS 1
#define BOARD_HAS_BUZZER 1

/* LCD and SD share SPI2. GPIO19 remains MISO; LCD uses software reset. */
#define TFT_CS 5
#define TFT_DC 4
#define TFT_RESET -1
#define SPI_CLOCK 18
#define SPI_MOSI 23
#define SPI_MISO 19
#define SD_CS 22

/* Active low; GPIO34/35 require external pull-ups. */
#define BUTTON_UP_PIN 2
#define BUTTON_DOWN_PIN 13
#define BUTTON_LEFT_PIN 27
#define BUTTON_RIGHT_PIN 35
#define BUTTON_A_PIN 34
#define BUTTON_B_PIN 12
#define BUZZER_PIN 14
#define I2C_SDA 21
#define I2C_SCL 15

#define LIGHT_CHANNEL ADC_CHANNEL_0
#define THERMISTOR_CHANNEL ADC_CHANNEL_3
#define ADC_REFERENCE 3.3f
#define THERMISTOR_SERIES 10000.0f
#define THERMISTOR_R25 10000.0f
#define THERMISTOR_BETA 3950.0f
/* Schematic: VCC -> R15 (NTC) -> GPIO39 -> R14 (10k) -> GND. */
#define THERMISTOR_TO_GROUND false
