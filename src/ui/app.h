#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "input.h"
#include "services/wifi_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One entry in the home menu. Every hook except `title` and `draw` is optional. */
typedef struct {
    const char *title;
    void (*init)(void);              /* Once at boot. */
    void (*enter)(void);             /* Opened from the home menu. */
    void (*leave)(void);             /* About to return to the home menu. */
    void (*tick)(uint32_t now);      /* Every loop while open, before input. */
    bool (*input)(shell_key_t key);  /* Return false to let B go back home. */
    bool (*back_long)(void);         /* Return true to consume a long B press. */
    void (*draw)(void);              /* Content area and footer. */
    const char *(*badge)(void);      /* Short state shown in the home menu. */
    void (*background_tick)(uint32_t now); /* Every loop, including while closed. */
    /* Full-screen frame output and held-key state; bypass menu key dispatch.
       tick/draw still run on the UI task. No status bar or toast is overlaid. */
    bool (*gameplay)(void);
} app_t;

extern const app_t wifi_app, light_app, thermometer_app, sound_app, morse_app,
    snake_app, twenty48_app, nes_app, buttons_app, mqtt_app, clock_app, timer_app, stopwatch_app,
    about_app, settings_app, files_app, emulator_app;

void emulator_open(const char *path);

typedef void (*shell_edit_done_t)(const char *value);

/* Services the shell offers to apps. */
void shell_open_app(const app_t *app);
void shell_close_app(void);
void shell_notify(const char *message);
void shell_edit(const char *title, const char *initial, size_t limit,
                shell_edit_done_t done);
const wifi_snapshot_t *shell_wifi(void);

#ifdef __cplusplus
}
#endif
