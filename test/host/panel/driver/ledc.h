#pragma once
#include <stdint.h>
#include "esp_err.h"
enum {LEDC_LOW_SPEED_MODE, LEDC_TIMER_1, LEDC_CHANNEL_1, LEDC_TIMER_10_BIT, LEDC_AUTO_CLK};
typedef struct { int speed_mode, duty_resolution, timer_num, freq_hz, clk_cfg; } ledc_timer_config_t;
typedef struct { int gpio_num, speed_mode, channel, timer_sel; uint32_t duty; } ledc_channel_config_t;
esp_err_t ledc_timer_config(const ledc_timer_config_t *config);
esp_err_t ledc_channel_config(const ledc_channel_config_t *config);
esp_err_t ledc_set_duty(int mode, int channel, uint32_t duty);
esp_err_t ledc_update_duty(int mode, int channel);
