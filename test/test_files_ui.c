/* Files must browse normally and handle .nes as an ordinary unsupported file.
   Link without any emulator or Wi-Fi suspend symbols to enforce detachment. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "apps/registry.h"
#include "ui/shell.h"
#include "ui/widgets.h"
#include "hal/sdcard.h"
#include "hal/display/display.h"
#include "apps/files/file_browser.h"

static bool mounted, mount_ok;
static char labels[16][FILE_NAME_MAX + 4], notice[64];
static int row_count, selection;
bool sdcard_mounted(void) { return mounted; }
esp_err_t sdcard_mount(void) { mounted = mount_ok; return mounted ? ESP_OK : 1; }
esp_err_t sdcard_retry(void) { return sdcard_mount(); }
void shell_notify(const char *text) { snprintf(notice, sizeof(notice), "%s", text); }
int ui_menu_move(int selected, int count, int delta) { return (selected + count + delta) % count; }
void ui_menu(int y, int height, int count, int selected, tm_option *options)
{
    (void)y; (void)height;
    assert(count <= 16); row_count = count; selection = selected;
    for (int i = 0; i < count; ++i) snprintf(labels[i], sizeof(labels[i]), "%s", options[i].text);
}
void display_text_fit(int x, int y, int width, uint16_t color, int scale, const char *text)
{
    (void)x; (void)y; (void)width; (void)color; (void)scale; (void)text;
}
static void select_label(const char *label)
{
    files_app.draw();
    int target;
    for (target = 0; target < row_count; ++target) if (!strcmp(labels[target], label)) break;
    assert(target < row_count);
    while (selection != target) { assert(files_app.input(KEY_DOWN)); files_app.draw(); }
    assert(files_app.input(KEY_A));
}

int main(void)
{
    assert(!mkdir(SDCARD_ROOT, 0700));
    char dir[FILE_PATH_MAX], path[FILE_PATH_MAX];
    snprintf(dir, sizeof(dir), "%s/roms", SDCARD_ROOT); assert(!mkdir(dir, 0700));
    snprintf(path, sizeof(path), "%s/roms/Test.NES", SDCARD_ROOT);
    FILE *fp = fopen(path, "wb"); assert(fp); fclose(fp);
    files_app.enter(); files_app.draw();
    assert(!strcmp(labels[0], "SD unavailable"));
    mount_ok = true; select_label("Reload SD"); select_label("+ roms");
    files_app.draw();
    for (int i = 0; i < row_count; ++i) assert(strcmp(labels[i], "Reload SD"));
    select_label("Test.NES");
    assert(!strcmp(notice, "File type unsupported"));
    files_app.draw(); assert(!strcmp(labels[selection], "Test.NES"));
    assert(files_app.input(KEY_B));
    files_app.draw(); assert(!strcmp(labels[0], "+ roms"));
    assert(!files_app.input(KEY_B));
    assert(!unlink(path)); assert(!rmdir(dir)); assert(!rmdir(SDCARD_ROOT));
    puts("Files browsing and NES launch detachment tests passed");
}
