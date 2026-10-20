#pragma once
#include <stddef.h>
#include "key.h"

/* Pure keyboard state, independent of rendering and physical button count. */
typedef enum { EDITING, ACCEPTED, CANCELLED } edit_result_t;
typedef struct { char text[129]; size_t length, limit; int row, column, page; } keyboard_t;
void keyboard_begin(keyboard_t *k, const char *initial, size_t limit);
/* Traverse all 40 characters and five controls on a device without directions. */
void keyboard_step(keyboard_t *k, bool forward);
edit_result_t keyboard_input(keyboard_t *k, shell_key_t key);
const char *keyboard_keys(const keyboard_t *k);
