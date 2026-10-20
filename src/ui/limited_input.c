#include "limited_input.h"
#include <stddef.h>
#include "BoardConfig.h"
typedef struct { bool click, hold, repeat; } events_t;
static void collect(tb_button *button, tb_event event, uint8_t clicks, void *user)
{
    (void)button; (void)clicks;
    events_t *e = user;
    if (event == TB_EVENT_CLICK) e->click = true;
    if (event == TB_EVENT_LONG_PRESS) e->hold = true;
    if (event == TB_EVENT_LONG_REPEAT) e->repeat = true;
}
void limited_input_init(limited_input_t *input)
{
    input->home_sent = false;
    for (int i = 0; i < 3; i++) {
        tb_config cfg = tb_default_config();
        cfg.debounce_ms = 25;
        cfg.click_ms = 0;
        cfg.long_press_ms = i == 2 ? 450 : 400;
        cfg.repeat_ms = i == 2 ? 800 : 110;
        tb_init(&input->buttons[i], &cfg);
    }
}
void limited_input_update(limited_input_t *input, const bool pressed[3], uint32_t now,
                           input_handler_t handler, void *user)
{
    events_t events[3] = {0};
    for (int i = 0; i < 3; i++) {
        tb_set_callback(&input->buttons[i], collect, &events[i]);
        tb_update(&input->buttons[i], pressed[i], now);
        tb_set_callback(&input->buttons[i], NULL, NULL);
    }
    if (!tb_is_pressed(&input->buttons[2])) input->home_sent = false;
    if (!handler) return;
    if (events[2].hold) handler(KEY_B, false, user);
    else if (events[2].repeat && !input->home_sent) {
        input->home_sent = true;
        handler(KEY_B, true, user);
    } else if (events[2].click) handler(KEY_A, false, user);
    else if (!tb_is_pressed(&input->buttons[2])) {
        for (int i = 0; i < 2; i++) {
            if (events[i].click) handler(i == 0 ? KEY_UP : KEY_DOWN, false, user);
            if (events[i].hold || events[i].repeat)
                handler(BOARD_TWO_BUTTONS ? KEY_UP : i == 0 ? KEY_LEFT : KEY_RIGHT, false, user);
        }
    }
}
bool limited_input_pressed(const limited_input_t *input, shell_key_t key)
{
    int i = key == KEY_UP || key == KEY_LEFT ? 0 : key == KEY_DOWN || key == KEY_RIGHT ? 1 : key == KEY_A || key == KEY_B ? 2 : -1;
    return i >= 0 && tb_is_pressed(&input->buttons[i]);
}
