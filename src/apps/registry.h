#pragma once
#include "boards/board.h"
#include "apps/app.h"

/* Built-in declarations and home entries share one board-selected catalog. */
#ifdef __cplusplus
extern "C" {
#endif
#define APP(app, icon) extern const app_t app;
#include "catalog.def"
#undef APP

/* Count and storage are derived from the same board-selected catalog. */
enum {
    APP_COUNT = 0
#define APP(app, icon) + 1
#include "catalog.def"
#undef APP
};
typedef struct {
    const app_t *app;
    const uint8_t *icon;
} app_entry_t;
extern const app_entry_t app_registry[APP_COUNT];
#ifdef __cplusplus
}
#endif
