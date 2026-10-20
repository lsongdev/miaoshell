#include "sdcard.h"
#include "spi_bus.h"
#include "boards/board.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_log.h"

#if BOARD_HAS_SDCARD
static sdmmc_card_t *card;

bool sdcard_mounted(void) { return card != NULL; }
uint64_t sdcard_capacity(void)
{
    return card ? (uint64_t)card->csd.capacity * card->csd.sector_size : 0;
}

esp_err_t sdcard_mount(void)
{
    if (card) return ESP_OK;
    esp_err_t err = shared_spi_init();
    if (err != ESP_OK) return err;
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SHARED_SPI_HOST;
    /* Conservative initial operating clock for a shared PCB bus. */
    host.max_freq_khz = 10000;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SHARED_SPI_HOST;
    slot.gpio_cs = SD_CS;
    const esp_vfs_fat_sdmmc_mount_config_t fs = {
        .format_if_mount_failed = false, .max_files = 4,
        .allocation_unit_size = 16 * 1024,
    };
    err = esp_vfs_fat_sdspi_mount(SDCARD_ROOT, &host, &slot, &fs, &card);
    if (err != ESP_OK) {
        card = NULL;
        ESP_LOGW("sdcard", "Mount failed: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI("sdcard", "Mounted, %llu MiB", sdcard_capacity() / (1024 * 1024));
    }
    return err;
}

esp_err_t sdcard_retry(void)
{
    if (card) {
        esp_err_t err = esp_vfs_fat_sdcard_unmount(SDCARD_ROOT, card);
        if (err != ESP_OK) return err;
        card = NULL;
    }
    return sdcard_mount();
}

#else
bool sdcard_mounted(void) { return false; }
uint64_t sdcard_capacity(void) { return 0; }
esp_err_t sdcard_mount(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t sdcard_retry(void) { return ESP_ERR_NOT_SUPPORTED; }
#endif
