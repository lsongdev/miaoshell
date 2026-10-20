#pragma once
#include "key.h"
#include <tinybutton.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { tb_button buttons[KEY_NONE]; } input_t;
void input_init(input_t *input);
/* Sample all keys first, then deliver events so a held B suppresses other keys. */
void input_update(input_t *input, const bool pressed[KEY_NONE], uint32_t now,
                  input_handler_t handler, void *user);
bool input_pressed(const input_t *input, shell_key_t key);
#ifdef __cplusplus
}
#endif
