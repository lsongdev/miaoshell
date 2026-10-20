#include "countdown.h"

void countdown_init(countdown_t *timer)
{
    *timer = (countdown_t){.duration_ms = 300000, .remaining_ms = 300000};
}

bool countdown_set(countdown_t *timer, uint32_t seconds)
{
    if (!seconds || seconds > COUNTDOWN_MAX_SECONDS ||
        timer->state == COUNTDOWN_RUNNING || timer->state == COUNTDOWN_PAUSED) return false;
    timer->duration_ms = seconds * 1000;
    countdown_reset(timer);
    return true;
}

void countdown_start(countdown_t *timer, uint32_t now)
{
    if (timer->state == COUNTDOWN_RUNNING) return;
    if (timer->state == COUNTDOWN_FINISHED) timer->remaining_ms = timer->duration_ms;
    timer->state = COUNTDOWN_RUNNING;
    timer->last = now;
}

bool countdown_tick(countdown_t *timer, uint32_t now)
{
    if (timer->state != COUNTDOWN_RUNNING) return false;
    uint32_t elapsed = now - timer->last;
    timer->last = now;
    if (elapsed >= timer->remaining_ms) {
        timer->remaining_ms = 0;
        timer->state = COUNTDOWN_FINISHED;
        return true;
    }
    timer->remaining_ms -= elapsed;
    return false;
}

bool countdown_pause(countdown_t *timer, uint32_t now)
{
    bool expired = countdown_tick(timer, now);
    if (timer->state == COUNTDOWN_RUNNING) timer->state = COUNTDOWN_PAUSED;
    return expired;
}

void countdown_reset(countdown_t *timer)
{
    timer->remaining_ms = timer->duration_ms;
    timer->state = COUNTDOWN_READY;
}
