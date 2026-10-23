/*
 * Arduino entry point, firmware startup and main loop.
 *
 * The Arduino core starts FreeRTOS, initialises NVS and then runs setup()
 * once and loop() forever on its loop task.
 */
#include <Arduino.h>

#include "version.h"
#include "boards/board.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "hal/spi_bus.h"
#include "hal/sdcard.h"
#include "esp_heap_caps.h"
#include "services/mqtt_service.h"
#include "services/wifi_manager.h"
#include "ui/shell.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include <stdio.h>
#ifdef XIAOMIAO_I2C_DIAGNOSTICS
#include "hal/motion.h"
#endif

namespace {
constexpr unsigned long kSerialBaud = 115200;
// Yields to lower-priority tasks (idle/watchdog) and sets the button poll rate.
constexpr uint32_t kLoopIntervalMs = 5;
}  // namespace

static const char *TAG = "firmware";

#ifdef XIAOMIAO_I2C_DIAGNOSTICS
/* Read-only probe of the I2C header; logs every responding address. */
static void i2c_diagnostics(void)
{
    motion_bus_t bus;
    if (motion_bus_init(&bus) != ESP_OK) return;
    motion_bus_diagnose(bus);
    i2c_driver_delete(bus);
}
#endif

void setup()
{
    Serial.begin(kSerialBaud);
    ESP_LOGI(TAG, "%s %s, ESP-IDF %s", FIRMWARE_NAME, FIRMWARE_VERSION, esp_get_idf_version());

    /* Arduino has already initialised NVS (erasing it on a layout change), so
       this only confirms it is usable before services read their settings. */
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(hardware_init());
    ESP_ERROR_CHECK(shared_spi_init());
    /* A missing/unformatted card must not prevent the shell from booting. */
    sdcard_mount();
    ESP_ERROR_CHECK(display_init());
    shell_splash();

#ifdef XIAOMIAO_I2C_DIAGNOSTICS
    i2c_diagnostics();
#endif

    ESP_ERROR_CHECK(wifi_manager_init());
    ESP_ERROR_CHECK(mqtt_service_init());
    shell_init();
    printf("Ready: free heap %u, minimum %u, largest internal block %u bytes\n",
        (unsigned)esp_get_free_heap_size(), (unsigned)esp_get_minimum_free_heap_size(),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    ESP_LOGI(TAG, "Ready, free heap %u bytes", (unsigned)esp_get_free_heap_size());
    ESP_LOGI(TAG, "PSRAM %u, internal free %u, largest internal block %u bytes",
        (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}

void loop()
{
    shell_tick();
    delay(kLoopIntervalMs);
}

#ifdef BOARD_M5STICKC
extern "C" int board_power_key(void);
#endif
extern "C" int board_read_key(void) {
    if (Serial.available()) return Serial.read();
#ifdef BOARD_M5STICKC
    return board_power_key();
#else
    return -1;
#endif
}
