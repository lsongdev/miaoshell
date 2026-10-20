#include "stopwatch.h"

void stopwatch_init(stopwatch_t *watch) { *watch = (stopwatch_t){0}; }
void stopwatch_reset(stopwatch_t *watch) { stopwatch_init(watch); }

void stopwatch_start(stopwatch_t *watch, uint32_t now)
{
    if (watch->state == STOPWATCH_RUNNING || watch->state == STOPWATCH_LIMIT) return;
    watch->last = now;
    watch->state = STOPWATCH_RUNNING;
}

void stopwatch_tick(stopwatch_t *watch, uint32_t now)
{
    if (watch->state != STOPWATCH_RUNNING) return;
    uint32_t delta = now - watch->last;
    watch->last = now;
    if (delta >= STOPWATCH_MAX_MS - watch->elapsed_ms) {
        watch->elapsed_ms = STOPWATCH_MAX_MS;
        watch->state = STOPWATCH_LIMIT;
    } else watch->elapsed_ms += delta;
}

void stopwatch_pause(stopwatch_t *watch, uint32_t now)
{
    stopwatch_tick(watch, now);
    if (watch->state == STOPWATCH_RUNNING) watch->state = STOPWATCH_PAUSED;
}
