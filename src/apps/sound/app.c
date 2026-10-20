#include <stdio.h>
#include "apps/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display/display.h"
#include "hal/hardware.h"

#define FREQ_MIN_HZ 100
#define FREQ_MAX_HZ 4000
#define FREQ_STEP_HZ 100
#define TONE_MS 200

static int frequency = 1000;
static uint32_t tone_until;   /* 0 while silent. */

static void stop(void)
{
    buzzer_stop();
    tone_until = 0;
}

static void tick(uint32_t now)
{
    if (tone_until && (int32_t)(now - tone_until) >= 0) stop();
}

static bool input(shell_key_t key)
{
    switch (key) {
    case KEY_LEFT:
        if (frequency > FREQ_MIN_HZ) frequency -= FREQ_STEP_HZ;
        return true;
    case KEY_RIGHT:
        if (frequency < FREQ_MAX_HZ) frequency += FREQ_STEP_HZ;
        return true;
    case KEY_A:
        buzzer_play(frequency);
        tone_until = hardware_millis() + TONE_MS;
        if (!tone_until) tone_until = 1;
        return true;
    default:
        return false;
    }
}

static void draw(void)
{
    char value[12];
    display_text(UI_MARGIN, 21, COLOR_MUTED, 1, "Buzzer tone");
    if (tone_until) {
        const char *playing = "Playing";
        display_text(LCD_WIDTH - UI_MARGIN - display_text_width(playing, 1), 21, COLOR_ACCENT, 1, playing);
    }
    snprintf(value, sizeof(value), "%d Hz", frequency);
    ui_text_center(38, COLOR_TEXT, 3, value);
    int percent = (frequency - FREQ_MIN_HZ) * 100 / (FREQ_MAX_HZ - FREQ_MIN_HZ);
    ui_progress(UI_MARGIN, 70, LCD_WIDTH - UI_MARGIN * 2, 6, percent, COLOR_ACCENT);

    snprintf(value, sizeof(value), "%d-%d Hz", FREQ_MIN_HZ, FREQ_MAX_HZ);
    ui_info_row(86, "Range", value);
    snprintf(value, sizeof(value), "%d Hz", FREQ_STEP_HZ);
    ui_info_row(86 + UI_LINE_H, "Step", value);
    snprintf(value, sizeof(value), "%d ms", TONE_MS);
    ui_info_row(86 + UI_LINE_H * 2, "Duration", value);
}

const app_t sound_app = {
    .title = "Sound",
    .leave = stop,
    .suspend = stop,
    .tick = tick,
    .input = input,
    .draw = draw,
};
