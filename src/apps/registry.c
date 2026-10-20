#include "registry.h"
#include "ui/icons.h"

_Static_assert(APP_COUNT <= UINT8_MAX, "tinymenu supports at most 255 home entries");

const app_entry_t app_registry[APP_COUNT] = {
#define APP(app, icon) {&app, icon},
#include "catalog.def"
#undef APP
};
