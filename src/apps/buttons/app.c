/* Live button tester laid out like the handheld: D-pad left, A/B right. */
#include <stdio.h>
#include "apps/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display/display.h"
#include "hal/hardware.h"

#define KEY_W 22
#define KEY_H 18

static const struct {
    const char *label, *name;
    int x, y;
} keys[KEY_NONE] = {
    [KEY_UP] = {"U", "Up", 34, 24},
    [KEY_DOWN] = {"D", "Down", 34, 68},
    [KEY_LEFT] = {"L", "Left", 10, 46},
    [KEY_RIGHT] = {"R", "Right", 58, 46},
    [KEY_A] = {"A", "A", 128, 36},
    [KEY_B] = {"B", "B", 100, 56},
};

static void draw(void)
{
    int pressed = -1;
    for (int i = 0; i < KEY_NONE; i++) {
        bool down = button_pressed((shell_key_t)i);
        if (down && pressed < 0) pressed = i;
        int x = keys[i].x, y = keys[i].y;
        if (down) display_fill_rect(x, y, KEY_W, KEY_H, COLOR_ACCENT);
        else display_rect(x, y, KEY_W, KEY_H, COLOR_DIVIDER);
        display_text(x + (KEY_W - 5) / 2, y + 5, down ? COLOR_ON_ACCENT : COLOR_MUTED, 1, keys[i].label);
    }

    ui_divider(96);
    if (pressed < 0) {
        ui_text_center(106, COLOR_MUTED, 1, "Press any button");
    } else {
        char text[32];
        snprintf(text, sizeof(text), "%s  GPIO%d", keys[pressed].name, button_pin((shell_key_t)pressed));
        ui_text_center(106, COLOR_TEXT, 1, text);
    }
}

const app_t buttons_app = {
    .title = "Buttons",
    .draw = draw,
};
