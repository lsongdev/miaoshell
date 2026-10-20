#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Logical input shared by applications and hardware adapters. */
typedef enum { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_A, KEY_B, KEY_NONE } shell_key_t;
typedef void (*input_handler_t)(shell_key_t key, bool long_press, void *user);
