#include "limited_input.h"
#include <stddef.h>

enum { PREVIOUS, NEXT, CONFIRM, BUTTON_COUNT };
typedef struct { bool click, hold, repeat; } events_t;

static void collect(tb_button *button, tb_event event, uint8_t clicks, void *user)
{
    (void)button;
    (void)clicks;
    events_t *events = user;
    if (event == TB_EVENT_CLICK) events->click = true;
    if (event == TB_EVENT_LONG_PRESS) events->hold = true;
    if (event == TB_EVENT_LONG_REPEAT) events->repeat = true;
}

void limited_input_init(limited_input_t *input, bool two_buttons)
{
    input->home_sent = false;
    input->two_buttons = two_buttons;
    for (int i = 0; i < BUTTON_COUNT; i++) {
        tb_config config = tb_default_config();
        config.debounce_ms = 25;
        config.click_ms = 0;
        config.long_press_ms = i == CONFIRM ? 450 : 400;
        config.repeat_ms = i == CONFIRM ? 800 : 110;
        tb_init(&input->buttons[i], &config);
    }
}

void limited_input_update(limited_input_t *input, const bool pressed[3], uint32_t now,
                          input_handler_t handler, void *user)
{
    events_t events[BUTTON_COUNT] = {0};
    for (int i = 0; i < BUTTON_COUNT; i++) {
        tb_set_callback(&input->buttons[i], collect, &events[i]);
        tb_update(&input->buttons[i], pressed[i], now);
        tb_set_callback(&input->buttons[i], NULL, NULL);
    }
    if (!tb_is_pressed(&input->buttons[CONFIRM])) input->home_sent = false;
    if (!handler) return;

    if (events[CONFIRM].hold) handler(KEY_B, false, user);
    else if (events[CONFIRM].repeat && !input->home_sent) {
        input->home_sent = true;
        handler(KEY_B, true, user);
    } else if (events[CONFIRM].click) handler(KEY_A, false, user);
    else if (!tb_is_pressed(&input->buttons[CONFIRM])) {
        for (int i = PREVIOUS; i <= NEXT; i++) {
            if (events[i].click) handler(i == PREVIOUS ? KEY_UP : KEY_DOWN, false, user);
            if (events[i].hold || events[i].repeat) {
                shell_key_t key = input->two_buttons ? KEY_UP :
                    i == PREVIOUS ? KEY_LEFT : KEY_RIGHT;
                handler(key, false, user);
            }
        }
    }
}

bool limited_input_pressed(const limited_input_t *input, shell_key_t key)
{
    /* These are physical aliases, just as up/left share a key on three-button
       devices. Two-button navigation uses NEXT for both up and down events. */
    if (input->two_buttons) {
        if (key == KEY_UP || key == KEY_DOWN) return tb_is_pressed(&input->buttons[NEXT]);
        if (key == KEY_A || key == KEY_B) return tb_is_pressed(&input->buttons[CONFIRM]);
        return false;
    }
    int index;
    switch (key) {
    case KEY_UP:
    case KEY_LEFT: index = PREVIOUS; break;
    case KEY_DOWN:
    case KEY_RIGHT: index = NEXT; break;
    case KEY_A:
    case KEY_B: index = CONFIRM; break;
    default: return false;
    }
    return tb_is_pressed(&input->buttons[index]);
}
