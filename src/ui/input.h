#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <tinybutton.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_A, KEY_B, KEY_NONE } shell_key_t;
typedef struct { tb_button buttons[KEY_NONE]; } input_t;
typedef void (*input_handler_t)(shell_key_t key, bool long_press, void *user);
void input_init(input_t *input);
/* Sample all keys first, then deliver events so a held B suppresses other keys. */
void input_update(input_t *input, const bool pressed[KEY_NONE], uint32_t now,
                  input_handler_t handler, void *user);
bool input_pressed(const input_t *input, shell_key_t key);
#ifdef __cplusplus
}
#endif
