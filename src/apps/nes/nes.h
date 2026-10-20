#pragma once
#include "apps/app.h"

/* Retained for future memory optimization. Excluded from production firmware;
   the shell and file manager do not expose or call this app. */
extern const app_t emulator_app;
void emulator_open(const char *path);
