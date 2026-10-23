#pragma once
#include <stdint.h>
#include "esp_err.h"
enum {GPIO_MODE_INPUT, GPIO_MODE_OUTPUT};
enum {GPIO_PULLDOWN_DISABLE, GPIO_PULLDOWN_ENABLE};
typedef struct { uint64_t pin_bit_mask; int mode, pull_down_en; } gpio_config_t;
esp_err_t gpio_config(const gpio_config_t *config);
int gpio_get_level(int pin);
esp_err_t gpio_set_level(int pin, int level);
