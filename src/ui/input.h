#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef enum { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_A, KEY_B, KEY_NONE } shell_key_t;
typedef enum { BACK_NONE, BACK_SHORT, BACK_LONG } back_event_t;
typedef struct { bool pressed, fired; uint32_t since; } back_state_t;
back_event_t back_update(back_state_t *b, bool pressed, uint32_t now);
typedef enum { EDITING, ACCEPTED, CANCELLED } edit_result_t;
typedef struct { char text[129]; size_t length, limit; int row, column, page; } keyboard_t;
void keyboard_begin(keyboard_t *k, const char *initial, size_t limit);
edit_result_t keyboard_input(keyboard_t *k, shell_key_t key);
const char *keyboard_keys(const keyboard_t *k);

#ifdef __cplusplus
}
#endif
