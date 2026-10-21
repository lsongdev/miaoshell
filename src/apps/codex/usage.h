#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

typedef struct {
    bool valid;
    double used_percent;
    uint32_t period_seconds;
    int64_t reset_at;
} codex_window_t;
typedef struct {
    codex_window_t primary, secondary, review_primary, review_secondary;
    char plan[32], credits[32];
    bool credits_valid, unlimited_credits;
} codex_usage_t;
/* now anchors reset_after_seconds when reset_at is absent. No account metadata is retained. */
bool codex_usage_parse(const char *json, int64_t now, codex_usage_t *out);
void codex_window_period(uint32_t seconds, char *text, size_t size);
