#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ui/key.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Singleton application. Hooks run on the UI task and must not block.
   title/draw are required; all other hooks are optional.
   enter/leave delimit an open instance; suspend/resume delimit child navigation.
   background_tick runs for registered apps even while closed or suspended. */
typedef struct {
    const char *title;
    void (*init)(void);              /* Once at boot. */
    void (*enter)(void);             /* Opened from the home menu. */
    void (*leave)(void);             /* Closing, including a return to home. */
    void (*suspend)(void);           /* A child is about to cover this app. */
    void (*resume)(void);            /* Child closed; restore this app's view. */
    void (*tick)(uint32_t now);      /* Every loop while open, before input. */
    bool (*input)(shell_key_t key);  /* Return false to let B close this app. */
    bool (*back_long)(void);         /* Return true to consume a long B press. */
    void (*draw)(void);              /* Content area and footer. */
    const char *(*badge)(void);      /* Short state shown in the home menu. */
    void (*background_tick)(uint32_t now); /* Every loop, including while closed. */
    /* Full-screen frame output and held-key state; bypass menu key dispatch.
       tick/draw still run on the UI task. No toast is overlaid. */
    bool (*fullscreen)(void);
} app_t;

#ifdef __cplusplus
}
#endif
