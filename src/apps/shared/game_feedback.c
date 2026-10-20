#include "game_feedback.h"
#include "hal/hardware.h"
#include "nvs.h"

void game_feedback_init(game_feedback_t *feedback, const char *score_key)
{
    *feedback = (game_feedback_t){.score_key = score_key};
    nvs_handle_t handle;
    if (nvs_open("games", NVS_READONLY, &handle) != ESP_OK) return;
    nvs_get_u32(handle, score_key, &feedback->best);
    nvs_close(handle);
}
void game_feedback_record(game_feedback_t *feedback, uint32_t score)
{
    if (score <= feedback->best) return;
    feedback->best = score;
    nvs_handle_t handle;
    if (nvs_open("games", NVS_READWRITE, &handle) != ESP_OK) return;
    if (nvs_set_u32(handle, feedback->score_key, score) == ESP_OK) nvs_commit(handle);
    nvs_close(handle);
}
void game_feedback_beep(game_feedback_t *feedback, int frequency, uint32_t duration_ms)
{
    buzzer_play(frequency);
    feedback->beep_until = hardware_millis() + duration_ms;
    if (!feedback->beep_until) feedback->beep_until = 1;
}
void game_feedback_stop(game_feedback_t *feedback)
{
    buzzer_stop();
    feedback->beep_until = 0;
}
void game_feedback_tick(game_feedback_t *feedback, uint32_t now)
{
    if (feedback->beep_until && (int32_t)(now - feedback->beep_until) >= 0)
        game_feedback_stop(feedback);
}
