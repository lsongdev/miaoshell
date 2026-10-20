#pragma once
#include <stdint.h>

/* Shared score storage and timed feedback; each game owns its state. */
typedef struct {
    const char *score_key;
    uint32_t best, beep_until;
} game_feedback_t;
void game_feedback_init(game_feedback_t *feedback, const char *score_key);
void game_feedback_record(game_feedback_t *feedback, uint32_t score);
void game_feedback_beep(game_feedback_t *feedback, int frequency, uint32_t duration_ms);
void game_feedback_stop(game_feedback_t *feedback);
void game_feedback_tick(game_feedback_t *feedback, uint32_t now);
