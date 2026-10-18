/* File manager and emulator app lifecycle with real storage browsing and core.
   Only the shell host, physical SD mount, LCD and keys are substituted. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ui/app.h"
#include "ui/widgets.h"
#include "hal/sdcard.h"
#include "hal/display.h"
#include "emulators/nes_player.h"
#include "services/file_browser.h"

static const app_t *active, *parent;
static uint32_t now;
static bool pressed[KEY_NONE], mounted, mount_ok;
static unsigned pixel_rows;
static char labels[16][FILE_NAME_MAX + 4], notice[64];
static int row_count;

int64_t esp_timer_get_time(void) { return (int64_t)now * 1000; }
uint32_t hardware_millis(void) { return now; }
bool button_pressed(shell_key_t key) { return pressed[key]; }
bool sdcard_mounted(void) { return mounted; }
esp_err_t sdcard_mount(void) { mounted = mount_ok; return mount_ok ? ESP_OK : 1; }
esp_err_t sdcard_retry(void) { return sdcard_mount(); }
void shell_notify(const char *text) { snprintf(notice, sizeof(notice), "%s", text); }
void shell_open_app(const app_t *app) {
    parent = active; active = app;
    if (app->enter) app->enter();
}
void shell_close_app(void) {
    if (active->leave) active->leave();
    active = parent; parent = NULL;
}
int ui_menu_move(int selected, int count, int delta) { return (selected + count + delta) % count; }
void ui_menu(int y, int height, int count, int selected, tm_option *options) {
    (void)y; (void)height; (void)selected;
    assert(count <= 16); row_count = count;
    for (int i = 0; i < count; ++i) snprintf(labels[i], sizeof(labels[i]), "%s", options[i].text);
}
void display_text_fit(int x, int y, int width, uint16_t color, int scale, const char *text) {
    (void)x; (void)y; (void)width; (void)color; (void)scale; (void)text;
}
void ui_text_center(int y, uint16_t color, int scale, const char *text) {
    (void)y; (void)color; (void)scale; (void)text;
}
void display_blit(int y, int rows, const uint16_t *pixels) {
    assert(y >= 0 && y + rows <= 128 && pixels); pixel_rows += rows;
}
static void key(shell_key_t k) {
    if (!active->input(k) && k == KEY_B) shell_close_app();
}
static void select_label(const char *label) {
    /* Every fresh folder and pause menu starts at row 0. */
    active->draw();
    int i;
    for (i = 0; i < row_count; ++i) if (!strcmp(labels[i], label)) break;
    assert(i < row_count);
    for (int j = 0; j < i; ++j) key(KEY_DOWN);
    key(KEY_A);
}
static void tick(unsigned ms) { now += ms; if (active->tick) active->tick(now); }

int main(void)
{
    assert(!mkdir(SDCARD_ROOT, 0700));
    char dir[FILE_PATH_MAX], path[FILE_PATH_MAX];
    snprintf(dir, sizeof(dir), "%s/roms", SDCARD_ROOT); assert(!mkdir(dir, 0700));
    snprintf(path, sizeof(path), "%s/roms/Test.NES", SDCARD_ROOT);
    uint8_t *rom = calloc(1, 16 + 16384 + 8192); assert(rom);
    memcpy(rom, "NES\x1a\x01\x01", 6);
    rom[16] = 0x4c; rom[17] = 0; rom[18] = 0x80; /* JMP $8000 */
    rom[16 + 0x3ffc] = 0; rom[16 + 0x3ffd] = 0x80;
    FILE *fp = fopen(path, "wb"); assert(fp);
    assert(fwrite(rom, 1, 16 + 16384 + 8192, fp) == 16 + 16384 + 8192);
    fclose(fp); free(rom);
    active = &files_app; active->enter(); active->draw();
    assert(!strcmp(labels[0], "SD unavailable"));
    mount_ok = true; select_label("Reload SD");
    select_label("+ roms");
    select_label("Test.NES");
    assert(active == &emulator_app && parent == &files_app);
    assert(!active->gameplay()); active->draw();
    pressed[KEY_A] = true; tick(5); assert(active->gameplay());
    tick(20); active->draw(); assert(pixel_rows >= 128);
    pressed[KEY_A] = false; tick(5); /* Release launch key gate. */
    pressed[KEY_B] = true; tick(1000); assert(active->gameplay());
    pressed[KEY_A] = true; tick(5); tick(799); assert(active->gameplay());
    tick(1); assert(!active->gameplay());
    memset(pressed, 0, sizeof(pressed));
    select_label("Start"); assert(active->gameplay());
    tick(5); tick(20);
    pressed[KEY_A] = pressed[KEY_B] = true; tick(5); tick(800);
    assert(!active->gameplay());
    memset(pressed, 0, sizeof(pressed));
    select_label("Exit to Files");
    assert(active == &files_app && !parent);
    active->draw(); assert(!strcmp(labels[0], ".. / Parent"));
    assert(!strcmp(labels[1], "Test.NES")); /* Original folder and selection remain. */
    key(KEY_A); /* Reopen same selection. */
    tick(5); assert(active->gameplay());
    /* Simulate shell long-B/home lifecycle cleanup, then a failed ROM load. */
    shell_close_app(); assert(active == &files_app);
    assert(!unlink(path));
    key(KEY_A); tick(5); assert(active == &emulator_app && !active->gameplay());
    active->draw(); key(KEY_B); assert(active == &files_app);
    key(KEY_B); /* Back to SD root. */
    active->draw(); assert(!strcmp(labels[0], "+ roms"));
    assert(!rmdir(dir)); assert(!rmdir(SDCARD_ROOT));
    puts("Files -> NES -> pause/start/exit -> original folder and load-failure tests passed");
}
