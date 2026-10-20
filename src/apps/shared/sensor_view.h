#pragma once
#include "ui/key.h"

/* One shared chart workspace, selected by the foreground sensor app. */
void sensor_view_enter(bool temperature);
void sensor_view_tick(uint32_t now);
bool sensor_view_input(shell_key_t key);
void sensor_view_draw(void);
