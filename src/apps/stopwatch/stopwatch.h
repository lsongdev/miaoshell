#pragma once
#include <stdint.h>

/* 99:59:59.99, displayed with hundredth-second precision. */
#define STOPWATCH_MAX_MS 359999990u
typedef enum { STOPWATCH_READY, STOPWATCH_RUNNING, STOPWATCH_PAUSED, STOPWATCH_LIMIT } stopwatch_state_t;
typedef struct {
    stopwatch_state_t state;
    uint32_t elapsed_ms, last;
} stopwatch_t;

void stopwatch_init(stopwatch_t *watch);
void stopwatch_start(stopwatch_t *watch, uint32_t now);
void stopwatch_pause(stopwatch_t *watch, uint32_t now);
void stopwatch_reset(stopwatch_t *watch);
/* Wrapping monotonic milliseconds; stops at the display limit without wrapping elapsed time. */
void stopwatch_tick(stopwatch_t *watch, uint32_t now);
