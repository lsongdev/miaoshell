#pragma once
#include "apps/app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Boot screen, shown while services start. Requires display_init(). */
void shell_splash(void);
/* Requires the Wi-Fi and MQTT services to be initialised. */
void shell_init(void);
/* Poll input, run the open app and redraw when needed. */
void shell_tick(void);

/* Navigation accepts singleton apps with a title and draw hook. Opening an
   existing stack entry, an invalid app, or an overflowing stack returns false
   without changing the current view/editor. */
bool shell_open_app(const app_t *app);
void shell_close_app(void);
void shell_home(void);
void shell_notify(const char *message);
typedef void (*shell_edit_done_t)(const char *value);
/* The value is valid only during the callback; copy it if needed afterwards.
   Navigation cancels editing. Completion may open a new editor or app.
   The editor supports up to 2048 bytes; smaller field limits are preserved. */
void shell_edit(const char *title, const char *initial, size_t limit,
                shell_edit_done_t done);

#ifdef __cplusplus
}
#endif
