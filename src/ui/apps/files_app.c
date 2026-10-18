#include "ui/app.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/display.h"
#include "hal/sdcard.h"
#include "services/file_browser.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* One bounded page, no open directory or file handles when launching an app. */
static file_browser_t browser;
static int selected, count;
static int parent_row, first_file, prev_row, next_row, refresh_row;
static tm_option options[FILE_PAGE_SIZE + 5];
static char labels[FILE_PAGE_SIZE][FILE_NAME_MAX + 4];
static char status[48];

static void row(const char *label) { options[count++] = (tm_option){.text = label}; }

static void scan(void)
{
    status[0] = 0;
    int err = sdcard_mounted() ? file_browser_scan(&browser, SDCARD_ROOT) : ENODEV;
    if (err) {
        browser.count = 0;
        browser.more = false;
        snprintf(status, sizeof(status), "%s", err == ENODEV ? "SD unavailable" :
            err == ENOENT ? "Folder missing" : "SD read failed");
    }
    count = 0;
    parent_row = prev_row = next_row = refresh_row = -1;
    if (browser.directory[0]) { parent_row = count; row(".. / Parent"); }
    first_file = count;
    for (size_t i = 0; i < browser.count; ++i) {
        snprintf(labels[i], sizeof(labels[i]), "%s%s", browser.entries[i].directory ? "+ " : "",
            browser.entries[i].name);
        row(labels[i]);
    }
    if (browser.offset) { prev_row = count; row("Previous page"); }
    if (browser.more) { next_row = count; row("Next page"); }
    if (!browser.count && !status[0]) snprintf(status, sizeof(status), "Empty folder");
    if (status[0]) row(status);
    if (!browser.directory[0]) {
        refresh_row = count;
        row("Reload SD");
    }
    if (selected >= count) selected = count - 1;
}

static void enter(void)
{
    browser = (file_browser_t){0};
    selected = 0;
    if (!sdcard_mounted()) sdcard_mount();
    scan();
}

static bool input(shell_key_t key)
{
    if (key == KEY_UP || key == KEY_DOWN) {
        selected = ui_menu_move(selected, count, key == KEY_UP ? -1 : 1);
    } else if (key == KEY_B) {
        if (!browser.directory[0]) return false;
        file_browser_parent(&browser);
        selected = 0;
        scan();
    } else if (key == KEY_A) {
        if (selected == parent_row) {
            file_browser_parent(&browser);
            selected = 0;
            scan();
        } else if (selected == refresh_row) {
            sdcard_retry();
            browser.offset = 0;
            selected = 0;
            scan();
        } else if (selected == prev_row || selected == next_row) {
            if (selected == prev_row) browser.offset -= FILE_PAGE_SIZE;
            else browser.offset += FILE_PAGE_SIZE;
            selected = 0;
            scan();
        } else if (selected >= first_file && selected < first_file + (int)browser.count) {
            size_t i = (size_t)(selected - first_file);
            if (browser.entries[i].directory) {
                if (file_browser_open(&browser, i)) shell_notify("Path too long");
                else { selected = 0; scan(); }
            } else if (file_is_nes(browser.entries[i].name)) {
                char path[FILE_PATH_MAX];
                if (file_browser_path(&browser, SDCARD_ROOT, browser.entries[i].name, path))
                    shell_notify("Path too long");
                else emulator_open(path);
            } else shell_notify("File type unsupported");
        }
    }
    return true;
}

static void draw(void)
{
    display_text_fit(4, UI_CONTENT_Y, LCD_WIDTH - 8, COLOR_MUTED, 1,
        browser.directory[0] ? browser.directory : "/ SDCard");
    ui_menu(31, LCD_HEIGHT - 31, count, selected, options);
}

const app_t files_app = {.title = "Files", .enter = enter, .input = input, .draw = draw};
/* NES launches the same browser, including its bounded storage and paging. */
const app_t nes_app = {.title = "NES", .enter = enter, .input = input, .draw = draw};
