#pragma once
/* XiaoMiao handheld board definition. Check every value before porting. */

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
