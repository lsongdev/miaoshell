#pragma once
#include <assert.h>
#include "esp_err.h"
#define ESP_ERROR_CHECK(call) assert((call) == ESP_OK)
#define ESP_RETURN_ON_ERROR(call, tag, message) do { \
    (void)(tag); (void)(message); esp_err_t err_ = (call); \
    if (err_ != ESP_OK) return err_; \
} while (0)
