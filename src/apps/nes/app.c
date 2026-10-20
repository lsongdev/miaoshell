#include "nes.h"
#include "ui/shell.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "apps/files/file_browser.h"
#include "apps/nes/nes_player.h"
#include "services/wifi_manager.h"
#include "esp_timer.h"
#include <stdio.h>
#include <string.h>

typedef enum { LOADING, RUNNING, PAUSED, FAILED } phase_t;
static nes_player_t player;
static phase_t phase;
static char rom_path[FILE_PATH_MAX], error[48];
static int selected;
static uint32_t chord_started;
static bool chord_active, release_gate, fresh_frame;
static uint8_t pulse;
static unsigned pulse_frames, frame_number;
static int64_t next_frame;
static uint32_t radio_requested;
static uint32_t load_started;

static void restore_radio(void)
{
    if (radio_requested && wifi_manager_suspend(false)) radio_requested = false;
}

static bool gameplay(void) { return phase == RUNNING; }
static bool all_released(void)
{
    for (int i = 0; i < KEY_NONE; ++i)
        if (button_pressed((shell_key_t)i)) return false;
    return true;
}

static void resume(void)
{
    phase = RUNNING;
    release_gate = true;
    chord_active = false;
    next_frame = esp_timer_get_time();
    fresh_frame = true;
}

static void enter(void)
{
    phase = LOADING;
    selected = 0;
    error[0] = 0;
    pulse = 0;
    pulse_frames = frame_number = 0;
    chord_active = fresh_frame = false;
    load_started = hardware_millis();
    radio_requested = wifi_manager_suspend(true);
    if (!radio_requested) {
        snprintf(error, sizeof(error), "Wi-Fi service busy");
        phase = FAILED;
    }
}

void emulator_open(const char *path)
{
    if (!path || strlen(path) >= sizeof(rom_path)) {
        shell_notify("Path too long");
        return;
    }
    if (shell_open_app(&emulator_app))
        snprintf(rom_path, sizeof(rom_path), "%s", path);
    else shell_notify("Cannot open NES");
}

static void leave(void) { nes_player_close(&player); restore_radio(); }

static void tick(uint32_t now)
{
    if (phase == LOADING) {
        wifi_snapshot_t wifi;
        wifi_manager_snapshot(&wifi);
        if (wifi.suspend_request != radio_requested || !wifi.suspended) {
            if (wifi.suspend_request != radio_requested && now - load_started < 5000) return;
            snprintf(error, sizeof(error), "Cannot suspend Wi-Fi");
            phase = FAILED;
            restore_radio();
            return;
        }
        const char *failure = nes_player_load(&player, rom_path);
        if (failure) {
            snprintf(error, sizeof(error), "%s", failure);
            phase = FAILED;
            restore_radio();
        } else resume();
        return;
    }
    if (phase != RUNNING) return;
    uint8_t pad = 0;
    if (release_gate) {
        if (all_released()) release_gate = false;
    } else {
        static const uint8_t mapping[KEY_NONE] = {
            NES_KEY_UP, NES_KEY_DOWN, NES_KEY_LEFT, NES_KEY_RIGHT, NES_KEY_A, NES_KEY_B,
        };
        for (int i = 0; i < KEY_NONE; ++i)
            if (button_pressed((shell_key_t)i)) pad |= mapping[i];
        if ((pad & (NES_KEY_A | NES_KEY_B)) == (NES_KEY_A | NES_KEY_B)) {
            if (!chord_active) { chord_active = true; chord_started = now; }
            if (now - chord_started >= 800) {
                phase = PAUSED;
                selected = 0;
                return;
            }
        } else chord_active = false;
    }
    int64_t current = esp_timer_get_time();
    if (current < next_frame) return;
    int64_t interval = 1000000 / player.refresh_rate;
    /* One simulation frame per loop. Render alternate frames (~30/25 FPS),
       allowing time for SPI and the rest of the shell. Skip stale deadlines
       after a stall rather than running an unbounded catch-up loop. */
    bool draw_frame = (frame_number++ & 1) == 0;
    if (pulse_frames) { pad |= pulse; --pulse_frames; }
    nes_player_frame(&player, pad, draw_frame);
    if (draw_frame) fresh_frame = true;
    next_frame += interval;
    if (current - next_frame > interval * 3) next_frame = current + interval;
}

static bool input(shell_key_t key)
{
    if (phase == RUNNING) return true;
    if (phase == FAILED || phase == LOADING) return key != KEY_B;
    if (key == KEY_UP || key == KEY_DOWN)
        selected = ui_menu_move(selected, 4, key == KEY_UP ? -1 : 1);
    else if (key == KEY_B) resume();
    else if (key == KEY_A) {
        if (selected == 3) { shell_home(); return true; }
        pulse = selected == 1 ? NES_KEY_START : selected == 2 ? NES_KEY_SELECT : 0;
        pulse_frames = pulse ? 2 : 0;
        resume();
    }
    return true;
}

static void draw(void)
{
    if (phase == RUNNING) {
        if (!fresh_frame) return;
        uint16_t row[LCD_WIDTH];
        for (int y = 0; y < LCD_HEIGHT; ++y) {
            nes_player_row(&player, y, row);
            display_blit(y, 1, row);
        }
        fresh_frame = false;
    } else if (phase == PAUSED) {
        static tm_option options[] = {
            {.text = "Resume"}, {.text = "Start"}, {.text = "Select"}, {.text = "Exit"},
        };
        ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, 4, selected, options);
    } else {
        const char *name = strrchr(rom_path, '/');
        display_text_fit(4, 27, LCD_WIDTH - 8, COLOR_TEXT, 1, name ? name + 1 : rom_path);
        ui_text_center(55, phase == FAILED ? COLOR_DANGER : COLOR_ACCENT, 1,
            phase == FAILED ? "Cannot load game" : "Loading NES...");
        if (phase == FAILED) display_text_fit(4, 78, LCD_WIDTH - 8, COLOR_MUTED, 1, error);
        else ui_text_center(95, COLOR_MUTED, 1, "Hold A+B: pause");
    }
}

const app_t emulator_app = {
    .title = "NES", .enter = enter, .leave = leave, .tick = tick,
    .input = input, .draw = draw, .fullscreen = gameplay,
};
