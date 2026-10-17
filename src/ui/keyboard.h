#pragma once
#include <stddef.h>
#include "input.h"

/* Restored from 6459c3a: pure keyboard state, independent of rendering. */
typedef enum { EDITING, ACCEPTED, CANCELLED } edit_result_t;
typedef struct { char text[129]; size_t length, limit; int row, column, page; } keyboard_t;
void keyboard_begin(keyboard_t *k, const char *initial, size_t limit);
edit_result_t keyboard_input(keyboard_t *k, shell_key_t key);
const char *keyboard_keys(const keyboard_t *k);
