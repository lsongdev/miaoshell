#include "input.h"
#include <stddef.h>

typedef struct { bool press, click, hold, repeat; } events_t;
static void collect(tb_button *button, tb_event event, uint8_t clicks, void *user)
{
    (void)button;
    (void)clicks;
    events_t *events = user;
    if (event == TB_EVENT_PRESS) events->press = true;
    if (event == TB_EVENT_CLICK) events->click = true;
    if (event == TB_EVENT_LONG_PRESS) events->hold = true;
    if (event == TB_EVENT_LONG_REPEAT) events->repeat = true;
}
void input_init(input_t *input)
{
    tb_config config = tb_default_config();
    config.debounce_ms = 15;
    config.click_ms = 0;
    for (int i = 0; i < KEY_NONE; i++) {
        config.long_press_ms = i == KEY_B ? 800 : i <= KEY_RIGHT ? 400 : 0;
        config.repeat_ms = i <= KEY_RIGHT ? 110 : 0;
        tb_init(&input->buttons[i], &config);
    }
}
void input_update(input_t *input, const bool pressed[KEY_NONE], uint32_t now,
                  input_handler_t handler, void *user)
{
    events_t events[KEY_NONE] = {0};
    for (int i = 0; i < KEY_NONE; i++) {
        tb_set_callback(&input->buttons[i], collect, &events[i]);
        tb_update(&input->buttons[i], pressed[i], now);
        tb_set_callback(&input->buttons[i], NULL, NULL);
    }
    if (!handler) return;
    if (events[KEY_B].hold) handler(KEY_B, true, user);
    else if (events[KEY_B].click) handler(KEY_B, false, user);
    else if (!input_pressed(input, KEY_B)) {
        for (int i = 0; i < KEY_B; i++) {
            bool repeat = i <= KEY_RIGHT && (events[i].hold || events[i].repeat);
            if (events[i].press || repeat) handler((shell_key_t)i, false, user);
        }
    }
}
bool input_pressed(const input_t *input, shell_key_t key)
{
    return (unsigned)key < KEY_NONE && tb_is_pressed(&input->buttons[key]);
}
