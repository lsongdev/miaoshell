/* System status and About pages. */
#include <stdio.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "firmware.h"
#include "hal/display.h"
#include "hal/hardware.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_private/esp_clk.h"
#include "esp_system.h"

static void draw_system(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash = 0;
    esp_flash_get_size(NULL, &flash);
    uint32_t seconds = hardware_millis() / 1000;

    char value[32];
    int y = 21;
    snprintf(value, sizeof(value), "ESP32 rev %d", chip.revision);
    ui_info_row(y, "Chip", value);
    snprintf(value, sizeof(value), "%d x %u MHz", chip.cores, (unsigned)(esp_clk_cpu_freq() / 1000000));
    ui_info_row(y += 15, "CPU", value);
    snprintf(value, sizeof(value), "%u KB", (unsigned)(esp_get_free_heap_size() / 1024));
    ui_info_row(y += 15, "Free RAM", value);
    snprintf(value, sizeof(value), "%u KB", (unsigned)(esp_get_minimum_free_heap_size() / 1024));
    ui_info_row(y += 15, "Min free", value);
    snprintf(value, sizeof(value), "%u MB", (unsigned)(flash / (1024 * 1024)));
    ui_info_row(y += 15, "Flash", value);
    snprintf(value, sizeof(value), "%ud %02u:%02u:%02u", (unsigned)(seconds / 86400),
             (unsigned)(seconds / 3600 % 24), (unsigned)(seconds / 60 % 60), (unsigned)(seconds % 60));
    ui_info_row(y += 15, "Uptime", value);
    ui_info_row(y += 15, "Battery", "Not available");
}

static void draw_about(void)
{
    ui_text_center(26, COLOR_ACCENT, 2, "XiaoMiao");
    ui_text_center(46, COLOR_MUTED, 1, "Handheld shell firmware");
    ui_divider(60);
    int y = 68;
    ui_info_row(y, "Version", FIRMWARE_VERSION);
    ui_info_row(y += 15, "Built", __DATE__);
    ui_info_row(y += 15, "SDK", esp_get_idf_version());
    ui_info_row(y += 15, "Display", "ST7735 160x128");
}

const app_t system_app = {
    .title = "System",
    .draw = draw_system,
};

const app_t about_app = {
    .title = "About",
    .draw = draw_about,
};
