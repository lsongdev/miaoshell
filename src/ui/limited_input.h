#pragma once
#include "input.h"
typedef struct {
    tb_button buttons[3];
    bool home_sent;
    bool two_buttons;
} limited_input_t;
void limited_input_init(limited_input_t *input, bool two_buttons);
/* Physical states: previous, next, confirm. Two-button boards use next/confirm. */
void limited_input_update(limited_input_t *input, const bool pressed[3], uint32_t now,
                           input_handler_t handler, void *user);
bool limited_input_pressed(const limited_input_t *input, shell_key_t key);
