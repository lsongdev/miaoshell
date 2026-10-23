#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifndef SDCARD_ROOT
#define SDCARD_ROOT "/sdcard"
#endif
#ifdef __cplusplus
extern "C" {
#endif

/* All calls run on the boot/UI task. Mount before the first LCD SPI traffic.
   Retry only after closing all files (never while the emulator is loaded). */
esp_err_t sdcard_mount(void);
esp_err_t sdcard_retry(void);
bool sdcard_mounted(void);
uint64_t sdcard_capacity(void);

#ifdef __cplusplus
}
#endif
