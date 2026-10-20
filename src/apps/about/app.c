/* Firmware and live system information share one scrollable About page. */
#include <stdio.h>
#include "apps/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "firmware.h"
#include "hal/hardware.h"
#include "hal/sdcard.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_private/esp_clk.h"
#include "esp_system.h"

static int selected;
static const char *const labels[] = {
    "Firmware", "Version", "Built", "SDK", "Display", "Chip", "CPU",
    "Free RAM", "Min free", "Flash", "Uptime", "Battery", "PSRAM", "SDCard",
};
#define ROW_COUNT ((int)(sizeof(labels) / sizeof(labels[0])))
static void enter(void) { selected = 0; }
static bool input(shell_key_t key)
{
    if (key == KEY_B) return false;
    if (key == KEY_UP) selected = ui_menu_move(selected, ROW_COUNT, -1);
    if (key == KEY_DOWN) selected = ui_menu_move(selected, ROW_COUNT, 1);
    return true;
}
static void draw(void)
{
    static tm_option options[ROW_COUNT];
    static char values[ROW_COUNT][64];
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash = 0;
    esp_flash_get_size(NULL, &flash);
    uint32_t seconds = hardware_millis() / 1000;
    snprintf(values[0], sizeof(values[0]), "%s", FIRMWARE_NAME);
    snprintf(values[1], sizeof(values[1]), "%s", FIRMWARE_VERSION);
    snprintf(values[2], sizeof(values[2]), "%s", __DATE__);
    snprintf(values[3], sizeof(values[3]), "%s", esp_get_idf_version());
    snprintf(values[4], sizeof(values[4]), "%s", DISPLAY_DESCRIPTION);
    snprintf(values[5], sizeof(values[5]), CHIP_DESCRIPTION " rev %d", chip.revision);
    snprintf(values[6], sizeof(values[6]), "%d x %u MHz", chip.cores, (unsigned)(esp_clk_cpu_freq() / 1000000));
    snprintf(values[7], sizeof(values[7]), "%u KB", (unsigned)(esp_get_free_heap_size() / 1024));
    snprintf(values[8], sizeof(values[8]), "%u KB", (unsigned)(esp_get_minimum_free_heap_size() / 1024));
    snprintf(values[9], sizeof(values[9]), "%u MB", (unsigned)(flash / (1024 * 1024)));
    snprintf(values[10], sizeof(values[10]), "%ud %02u:%02u:%02u", (unsigned)(seconds / 86400),
             (unsigned)(seconds / 3600 % 24), (unsigned)(seconds / 60 % 60), (unsigned)(seconds % 60));
    snprintf(values[11], sizeof(values[11]), "Not available");
    snprintf(values[12], sizeof(values[12]), "%u KB",
        (unsigned)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024));
    if (sdcard_mounted())
        snprintf(values[13], sizeof(values[13]), "%llu MB", sdcard_capacity() / (1024 * 1024));
    else snprintf(values[13], sizeof(values[13]), "Unavailable");
    for (int i = 0; i < ROW_COUNT; i++)
        options[i] = (tm_option){.text=labels[i], .kind=TM_OPTION_TEXT, .content=values[i], .mark=' '};
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, ROW_COUNT, selected, options);
}
const app_t about_app = {.title="About", .enter=enter, .input=input, .draw=draw};
