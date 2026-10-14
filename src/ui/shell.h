#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Boot screen, shown while services start. Requires display_init(). */
void shell_splash(void);
/* Requires the Wi-Fi and MQTT services to be initialised. */
void shell_init(void);
/* Poll input, run the open app and redraw when needed. */
void shell_tick(void);

#ifdef __cplusplus
}
#endif
