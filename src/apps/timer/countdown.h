#pragma once
#include <stdbool.h>
#include <stdint.h>

#define COUNTDOWN_MAX_SECONDS 5999u
typedef enum { COUNTDOWN_READY, COUNTDOWN_RUNNING, COUNTDOWN_PAUSED, COUNTDOWN_FINISHED } countdown_state_t;
typedef struct {
    countdown_state_t state;
    uint32_t duration_ms, remaining_ms, last;
} countdown_t;

void countdown_init(countdown_t *timer);
bool countdown_set(countdown_t *timer, uint32_t seconds);
void countdown_start(countdown_t *timer, uint32_t now);
/* True if expiration occurred while accounting for time before pausing. */
bool countdown_pause(countdown_t *timer, uint32_t now);
void countdown_reset(countdown_t *timer);
/* True exactly once when a running timer expires. Uses wrapping milliseconds. */
bool countdown_tick(countdown_t *timer, uint32_t now);
